#include "adbmanager.h"
#include "emulatorgrpc.h"

#include "appsettings.h"
#include "logmodel.h"

#include <QDateTime>
#include <QGuiApplication>
#include <QIcon>
#include <QImageReader>
#include <QRegion>
#include <QWindow>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <QtEndian>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QXmlStreamReader>
#include <QMutex>
#include <QMutexLocker>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QSet>
#include <QTextStream>
#include <QUrl>

#ifdef KRYU_HAVE_FFMPEG
extern "C" {
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
}
#endif

#include <algorithm>
#include <chrono>
#include <utility>
#include <functional>
#include <memory>

static const QString kLogSource = QStringLiteral("devices"); // Logs page source

// ---------------- AdbScreenProvider ----------------

QImage AdbScreenProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    QMutexLocker lock(&m_mutex);
    QImage img = m_images.value(id.section(QLatin1Char('?'), 0, 0));
    if (size)
        *size = img.size();
    if (requestedSize.isValid() && !img.isNull())
        img = img.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return img;
}

void AdbScreenProvider::store(const QString &serial, const QImage &image)
{
    QMutexLocker lock(&m_mutex);
    m_images.insert(serial, image);
}

// ---------------- AdbManager ----------------

namespace {
QSettings store() { return QSettings(QStringLiteral("Kryu"), QStringLiteral("AndroidSdkManager")); }

// Emulator skin `layout` files are nested "key value" / "key { ... }" blocks.
QVariantMap parseSkinBlock(const QStringList &tokens, int &i)
{
    QVariantMap map;
    while (i < tokens.size()) {
        const QString tok = tokens.at(i++);
        if (tok == QLatin1String("}"))
            break;
        if (i < tokens.size() && tokens.at(i) == QLatin1String("{")) {
            ++i;
            map.insert(tok, parseSkinBlock(tokens, i));
        } else if (i < tokens.size()) {
            map.insert(tok, tokens.at(i++));
        }
    }
    return map;
}
} // namespace

// Monotonic milliseconds, shared by the decoder and GUI threads.
static double monoMs()
{
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

// ---------------- StreamDecoder ----------------

// Decodes scrcpy's H.264 packets on its own thread and hands finished
// frames to the GUI thread. Each packet is decoded as soon as it arrives
// (no player clock, no buffering), like scrcpy itself.
class StreamDecoder : public QObject
{
    Q_OBJECT
public:
    StreamDecoder()
    {
#ifdef KRYU_HAVE_FFMPEG
        if (const AVCodec *codec = avcodec_find_decoder(AV_CODEC_ID_H264)) {
            m_ctx = avcodec_alloc_context3(codec);
            m_ctx->flags |= AV_CODEC_FLAG_LOW_DELAY;
            // Frame threading holds back one frame per thread (seconds when
            // the screen is idle and frames come ~10/s); slices don't.
            m_ctx->thread_type = FF_THREAD_SLICE;
            if (avcodec_open2(m_ctx, codec, nullptr) < 0)
                avcodec_free_context(&m_ctx);
        }
        m_packet = av_packet_alloc();
        m_frame = av_frame_alloc();
        m_last = av_frame_alloc();
#endif
    }
    ~StreamDecoder() override
    {
#ifdef KRYU_HAVE_FFMPEG
        sws_freeContext(m_sws);
        av_frame_free(&m_last);
        av_frame_free(&m_frame);
        av_packet_free(&m_packet);
        avcodec_free_context(&m_ctx);
#endif
    }
    static bool available()
    {
#ifdef KRYU_HAVE_FFMPEG
        return avcodec_find_decoder(AV_CODEC_ID_H264) != nullptr;
#else
        return false;
#endif
    }

    // Socket bytes: [12-byte header][packet]... (scrcpy frame meta).
    // Takes over the live video socket: from here on bytes are read and
    // decoded on this thread, never waiting for the GUI thread (which
    // blocks on vsync while rendering). Call in this thread.
    void adopt(QTcpSocket *sock)
    {
        sock->setParent(this); // deleted with the decoder
        const auto read = [this, sock] {
            {
                QMutexLocker lock(&m_inMutex);
                if (m_incoming.isEmpty())
                    m_arrived = monoMs();
                m_incoming.append(sock->readAll());
            }
            process();
        };
        connect(sock, &QTcpSocket::readyRead, this, read);
        connect(sock, &QTcpSocket::disconnected, this, &StreamDecoder::closed);
        read(); // whatever arrived during the hand-over
    }

    // Called on the GUI thread; work is coalesced so a slow decoder never
    // builds a queue (the latency that grows and grows).
    void push(const QByteArray &bytes)
    {
        QMutexLocker lock(&m_inMutex);
        if (m_incoming.isEmpty())
            m_arrived = monoMs();
        m_incoming.append(bytes);
        if (std::exchange(m_scheduled, true))
            return;
        QMetaObject::invokeMethod(this, &StreamDecoder::process, Qt::QueuedConnection);
    }

private:
    void process()
    {
        QByteArray bytes;
        {
            QMutexLocker lock(&m_inMutex);
            bytes.swap(m_incoming);
            m_scheduled = false;
            m_batchArrived = m_arrived;
        }
        m_pending.append(bytes);
        // Every packet must be decoded (frames depend on each other), but
        // only the newest picture is converted and shown.
        m_decoded = false;
        while (m_pending.size() >= 12) {
            const auto *h = reinterpret_cast<const uchar *>(m_pending.constData());
            const quint32 size = qFromBigEndian<quint32>(h + 8);
            if (size > 64u * 1024 * 1024) { // not a scrcpy stream
                emit failed(QStringLiteral("bad packet header"));
                m_pending.clear();
                return;
            }
            if (quint32(m_pending.size()) < 12 + size)
                break;
            const bool config = h[0] & 0x40;
            const QByteArray packet = m_pending.mid(12, size);
            m_pending.remove(0, 12 + size);
            if (config) // SPS/PPS: goes in front of the next frame
                m_config = packet;
            else {
                decode(m_config + packet);
                m_config.clear();
            }
        }
        if (m_decoded)
            publish();
    }

public:

    // Latest decoded frame; older ones are dropped if the GUI falls behind.
    QImage takeFrame(double *arrived)
    {
        QMutexLocker lock(&m_frameMutex);
        m_signalled = false;
        *arrived = m_latestArrived;
        return std::exchange(m_latest, QImage());
    }

signals:
    void frameAvailable();
    void closed();
    void failed(const QString &why);

private:
    void decode(const QByteArray &data)
    {
#ifdef KRYU_HAVE_FFMPEG
        if (!m_ctx)
            return;
        m_packet->data = reinterpret_cast<uint8_t *>(const_cast<char *>(data.constData()));
        m_packet->size = int(data.size());
        if (avcodec_send_packet(m_ctx, m_packet) < 0)
            return; // a broken packet; the next keyframe recovers
        while (avcodec_receive_frame(m_ctx, m_frame) == 0) {
            // receive_frame clears m_frame on every call, so keep a ref.
            av_frame_unref(m_last);
            av_frame_move_ref(m_last, m_frame);
            m_decoded = true;
        }
#else
        Q_UNUSED(data)
#endif
    }

    void publish()
    {
#ifdef KRYU_HAVE_FFMPEG
        const int w = m_last->width, h = m_last->height;
        m_sws = sws_getCachedContext(m_sws, w, h, AVPixelFormat(m_last->format), w, h,
                                     AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
        if (!m_sws)
            return;
        QImage out(w, h, QImage::Format_RGBA8888);
        uint8_t *dst[1] = {out.bits()};
        const int dstStride[1] = {int(out.bytesPerLine())};
        sws_scale(m_sws, m_last->data, m_last->linesize, 0, h, dst, dstStride);
        bool notify;
        {
            QMutexLocker lock(&m_frameMutex);
            m_latest = out;
            m_latestArrived = m_batchArrived;
            notify = !std::exchange(m_signalled, true);
        }
        if (notify) // one pending notification at most
            emit frameAvailable();
#endif
    }

#ifdef KRYU_HAVE_FFMPEG
    AVCodecContext *m_ctx = nullptr;
    AVPacket *m_packet = nullptr;
    AVFrame *m_frame = nullptr;
    AVFrame *m_last = nullptr;
    SwsContext *m_sws = nullptr;
#endif
    QByteArray m_pending;
    QByteArray m_config;
    QMutex m_inMutex;
    QByteArray m_incoming;
    double m_arrived = 0;      // first byte of the pending batch
    double m_batchArrived = 0; // ... of the batch being decoded
    double m_latestArrived = 0;
    bool m_scheduled = false;
    bool m_decoded = false;
    QMutex m_frameMutex;
    QImage m_latest;
    bool m_signalled = false;
};

// ---------------- AdbManager ----------------

AdbManager::AdbManager(AppSettings *settings, LogModel *log, AdbScreenProvider *screens, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_log(log)
    , m_screens(screens)
{
    m_poll.setInterval(3000);
    connect(&m_poll, &QTimer::timeout, this, &AdbManager::refresh);
    connect(&m_statsTimer, &QTimer::timeout, this, &AdbManager::publishStats);
    m_routeTimer.setSingleShot(true);
    connect(&m_routeTimer, &QTimer::timeout, this, &AdbManager::routeStep);
    m_wakeWatch.setInterval(2000);
    connect(&m_wakeWatch, &QTimer::timeout, this, &AdbManager::watchWakefulness);
    m_awakeBeat.setInterval(10000);
    connect(&m_awakeBeat, &QTimer::timeout, this, [this] {
        for (const QString &serial : std::as_const(m_known))
            if (isKeptAwake(serial))
                runAdb({QStringLiteral("-s"), serial, QStringLiteral("shell"),
                        QStringLiteral("touch /data/local/tmp/kryu-awake")});
    });
    m_awakeBeat.start();
}

AdbManager::~AdbManager()
{
    stopMirror();
    cancelCommand();
    for (const QString &serial : m_audio.keys())
        setAudio(serial, false);
}

void AdbManager::setActive(bool active)
{
    if (m_active == active)
        return;
    m_active = active;
    if (active) {
        refresh();
        m_poll.start();
    } else {
        m_poll.stop();
    }
    emit activeChanged();
}

QString AdbManager::adbPath() const
{
#ifdef Q_OS_WIN
    const QString exe = QStringLiteral("adb.exe");
#else
    const QString exe = QStringLiteral("adb");
#endif
    const QString bundled = m_settings->sdkPath() + QStringLiteral("/platform-tools/") + exe;
    if (m_settings->toolsSource() != QLatin1String("system") && QFileInfo::exists(bundled))
        return bundled;
    const QString sys = QStandardPaths::findExecutable(QStringLiteral("adb"));
    return sys.isEmpty() && QFileInfo::exists(bundled) ? bundled : sys;
}

bool AdbManager::adbAvailable() const { return !adbPath().isEmpty(); }

bool AdbManager::scrcpyAvailable() const
{
    return !QStandardPaths::findExecutable(QStringLiteral("scrcpy")).isEmpty();
}

void AdbManager::runAdb(const QStringList &args, const std::function<void(const QString &)> &done,
                        int timeoutMs, const std::function<void(const QString &)> &failed)
{
    const QString adb = adbPath();
    if (adb.isEmpty()) {
        const QString text = tr("adb not found. Install Platform-Tools from SDK Packages.");
        m_log->error(kLogSource, text);
        if (failed)
            failed(text);
        return;
    }
    auto *p = new QProcess(this);
    p->setProcessChannelMode(QProcess::MergedChannels);
    auto *timer = new QTimer(p);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, p, &QProcess::kill);
    connect(p, &QProcess::finished, this, [this, p, args, done, failed](int code, QProcess::ExitStatus status) {
        const QString out = QString::fromUtf8(p->readAll());
        p->deleteLater();
        if (code != 0 || status != QProcess::NormalExit) {
            m_log->error(kLogSource, tr("adb %1 failed: %2").arg(args.join(QLatin1Char(' ')), out.trimmed()));
            if (failed)
                failed(out.trimmed());
            return;
        }
        if (done)
            done(out);
    });
    p->start(adb, args);
    timer->start(timeoutMs);
}

void AdbManager::refresh()
{
    const QString adb = adbPath();
    if (m_polling || adb.isEmpty())
        return;
    m_polling = true;
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p](int code) {
        const QString out = QString::fromUtf8(p->readAllStandardOutput());
        p->deleteLater();
        m_polling = false;
        if (code == 0)
            parseDevices(out);
    });
    p->start(adb, {QStringLiteral("devices"), QStringLiteral("-l")});
}

void AdbManager::parseDevices(const QString &output)
{
    // "<serial>  device product:x model:Pixel_7 device:y transport_id:3"
    const QVariantList savedList = saved();
    const QVariantMap names = store().value(QStringLiteral("adb/names")).toMap();
    QVariantList list;
    QSet<QString> seen;
    for (const QString &raw : output.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1String("List of devices")) || line.startsWith(QLatin1Char('*')))
            continue;
        const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")));
        if (parts.size() < 2)
            continue;
        const QString serial = parts.at(0);
        seen.insert(serial);
        QVariantMap d{{"serial", serial}, {"state", parts.at(1)},
                      {"wireless", serial.contains(QLatin1Char(':')) || serial.contains(QLatin1String("._adb-tls-connect"))},
                      {"emulator", serial.startsWith(QLatin1String("emulator-"))}};
        for (const QString &kv : parts.mid(2)) {
            const int c = kv.indexOf(QLatin1Char(':'));
            if (c > 0 && kv.left(c) == QLatin1String("model"))
                d.insert(QStringLiteral("model"), kv.mid(c + 1).replace(QLatin1Char('_'), QLatin1Char(' ')));
        }
        const QVariantMap extra = m_details.value(serial);
        for (auto it = extra.cbegin(); it != extra.cend(); ++it)
            d.insert(it.key(), it.value());
        QString name = d.value(QStringLiteral("avdName"), d.value(QStringLiteral("model"))).toString();
        for (const QVariant &s : savedList) {
            const QVariantMap m = s.toMap();
            if (m.value(QStringLiteral("address")).toString() == serial) {
                d.insert(QStringLiteral("saved"), true);
                name = m.value(QStringLiteral("name")).toString();
            }
        }
        // A name given with Rename wins, on any connection.
        const QString hw = d.value(QStringLiteral("hwSerial")).toString();
        if (!hw.isEmpty() && names.contains(hw)) {
            name = names.value(hw).toString();
            d.insert(QStringLiteral("renamed"), true);
        }
        d.insert(QStringLiteral("name"), name.isEmpty() ? serial : name);
        list.append(d);
        if (m_polledOnce && !m_known.contains(serial))
            m_log->info(kLogSource, tr("Connected: %1 (%2)").arg(name.isEmpty() ? serial : name, serial));
        // Keep Awake lasts one connection: back after a cable pull, a Wi-Fi
        // drop or a Kryu restart, put the device's own settings back.
        if (!m_known.contains(serial) && d.value(QStringLiteral("state")) == QLatin1String("device"))
            restoreAwake(serial);
        // A booting emulator answers part of it (or nothing): ask again
        // until the model, screen and AVD name are all known.
        const QVariantMap known = m_details.value(serial);
        const bool complete = !known.value(QStringLiteral("model")).toString().isEmpty()
                              && known.contains(QStringLiteral("width"))
                              && (!d.value(QStringLiteral("emulator")).toBool() || known.contains(QStringLiteral("avdName")));
        if (d.value(QStringLiteral("state")) == QLatin1String("device") && !complete
            && QDateTime::currentMSecsSinceEpoch() - m_detailsAsked.value(serial) > 8000)
            fetchDetails(serial);
    }
    // Forget details of devices that went away (they may come back changed).
    for (auto it = m_details.begin(); it != m_details.end();)
        it = seen.contains(it.key()) ? std::next(it) : m_details.erase(it);
    for (auto it = m_detailsAsked.begin(); it != m_detailsAsked.end();)
        it = seen.contains(it.key()) ? std::next(it) : m_detailsAsked.erase(it);
    for (const QString &serial : std::as_const(m_known))
        if (!seen.contains(serial))
            m_log->info(kLogSource, tr("Disconnected: %1").arg(serial));
    for (const QString &serial : QStringList(m_stopping))
        if (!seen.contains(serial))
            setStopping(serial, false);
    m_known = seen; // devices on the last poll (m_devices is cleared to force a refresh)
    m_polledOnce = true;
    if (list != m_devices) {
        m_devices = list;
        emit devicesChanged();
    }
    if (!m_mirrorSerial.isEmpty() && !seen.contains(m_mirrorSerial))
        stopMirror();
}

void AdbManager::fetchDetails(const QString &serial)
{
    m_detailsAsked.insert(serial, QDateTime::currentMSecsSinceEpoch());
    if (!m_details.contains(serial))
        m_details.insert(serial, {});
    const QString script = QStringLiteral(
        "getprop ro.product.manufacturer; getprop ro.product.model; getprop ro.build.version.release; "
        "getprop ro.build.version.sdk; getprop ro.product.cpu.abi; getprop ro.serialno; "
        "echo __WM__; wm size; wm density; "
        "dumpsys battery | grep -m1 level");
    runAdb({QStringLiteral("-s"), serial, QStringLiteral("shell"), script}, [this, serial](const QString &out) {
        const QStringList lines = out.split(QLatin1Char('\n'));
        QVariantMap d;
        const QStringList keys = {QStringLiteral("manufacturer"), QStringLiteral("model"),
                                  QStringLiteral("android"), QStringLiteral("sdk"), QStringLiteral("abi"),
                                  QStringLiteral("hwSerial")};
        for (int i = 0; i < keys.size() && i < lines.size(); ++i)
            d.insert(keys.at(i), lines.at(i).trimmed());
        // `wm size` prints "Physical size: WxH" and maybe "Override size: WxH" (last wins).
        const QRegularExpression sizeRe(QStringLiteral("size:\\s*(\\d+)x(\\d+)"));
        auto it = sizeRe.globalMatch(out);
        while (it.hasNext()) {
            const auto m = it.next();
            d.insert(QStringLiteral("width"), m.captured(1).toInt());
            d.insert(QStringLiteral("height"), m.captured(2).toInt());
        }
        const auto dens = QRegularExpression(QStringLiteral("density:\\s*(\\d+)")).match(out);
        if (dens.hasMatch())
            d.insert(QStringLiteral("density"), dens.captured(1).toInt());
        const auto bat = QRegularExpression(QStringLiteral("level:\\s*(\\d+)")).match(out);
        if (bat.hasMatch())
            d.insert(QStringLiteral("battery"), bat.captured(1).toInt());
        // Keep the AVD name if that reply arrived first.
        const QVariant avdName = m_details.value(serial).value(QStringLiteral("avdName"));
        if (avdName.isValid())
            d.insert(QStringLiteral("avdName"), avdName);
        m_details.insert(serial, d);
        refresh();
    }, 15000);
    // Emulators: show the AVD name instead of "sdk_gphone64_x86_64".
    if (serial.startsWith(QLatin1String("emulator-"))) {
        runAdb({QStringLiteral("-s"), serial, QStringLiteral("emu"), QStringLiteral("avd"), QStringLiteral("name")},
               [this, serial](const QString &out) {
                   const QString name = out.section(QLatin1Char('\n'), 0, 0).trimmed();
                   if (name.isEmpty() || !m_details.contains(serial))
                       return;
                   m_details[serial].insert(QStringLiteral("avdName"), name);
                   refresh();
               }, 15000);
    }
}

void AdbManager::pair(const QString &address, const QString &code)
{
    m_log->info(kLogSource, tr("Pairing with %1 …").arg(address));
    runAdb({QStringLiteral("pair"), address.trimmed(), code.trimmed()}, [this](const QString &out) {
        m_log->info(kLogSource, out.trimmed());
        refresh();
    });
}

void AdbManager::connectDevice(const QString &address)
{
    m_log->info(kLogSource, tr("Connecting to %1 …").arg(address));
    runAdb({QStringLiteral("connect"), address.trimmed()}, [this](const QString &out) {
        // adb connect exits 0 even on "failed to connect".
        if (out.contains(QLatin1String("failed")) || out.contains(QLatin1String("cannot")))
            m_log->error(kLogSource, out.trimmed());
        else
            m_log->info(kLogSource, out.trimmed());
        refresh();
    });
}

void AdbManager::disconnectDevice(const QString &serial)
{
    runAdb({QStringLiteral("disconnect"), serial}, [this](const QString &out) {
        m_log->info(kLogSource, out.trimmed());
        refresh();
    });
}

QVariantList AdbManager::saved() const
{
    return store().value(QStringLiteral("adb/saved")).toList();
}

void AdbManager::saveDevice(const QString &address, const QString &name, const QString &model)
{
    if (address.trimmed().isEmpty())
        return;
    QVariantList list = saved();
    QVariantMap entry{{"address", address.trimmed()}, {"name", name.trimmed().isEmpty() ? model : name.trimmed()},
                      {"model", model}};
    bool replaced = false;
    for (QVariant &v : list) {
        if (v.toMap().value(QStringLiteral("address")) == entry.value(QStringLiteral("address"))) {
            v = entry;
            replaced = true;
        }
    }
    if (!replaced)
        list.append(entry);
    store().setValue(QStringLiteral("adb/saved"), list);
    emit savedChanged();
    m_devices.clear(); // re-apply saved names on the next poll
    refresh();
}

void AdbManager::renameDevice(const QString &serial, const QString &name)
{
    QString hw;
    for (const QVariant &v : std::as_const(m_devices))
        if (v.toMap().value(QStringLiteral("serial")).toString() == serial)
            hw = v.toMap().value(QStringLiteral("hwSerial")).toString();
    if (hw.isEmpty())
        hw = serial; // details not read yet: the adb serial will do
    QVariantMap names = store().value(QStringLiteral("adb/names")).toMap();
    const QString clean = name.trimmed().left(80);
    if (clean.isEmpty())
        names.remove(hw);
    else
        names.insert(hw, clean);
    store().setValue(QStringLiteral("adb/names"), names);
    m_devices.clear(); // re-apply names on the next poll
    refresh();
}

void AdbManager::forgetDevice(const QString &address)
{
    QVariantList list = saved();
    list.erase(std::remove_if(list.begin(), list.end(), [&](const QVariant &v) {
        return v.toMap().value(QStringLiteral("address")).toString() == address;
    }), list.end());
    store().setValue(QStringLiteral("adb/saved"), list);
    emit savedChanged();
    m_devices.clear();
    refresh();
}

QString AdbManager::frameFor(const QString &serial) const
{
    return store().value(QStringLiteral("adb/frames/") + QString(serial).replace(QLatin1Char('/'), QLatin1Char('_')),
                         QStringLiteral("auto")).toString();
}

void AdbManager::setFrameFor(const QString &serial, const QString &skinPath)
{
    store().setValue(QStringLiteral("adb/frames/") + QString(serial).replace(QLatin1Char('/'), QLatin1Char('_')),
                     skinPath);
}

static QString awakeKey(const QString &serial)
{
    return QStringLiteral("adb/awake/") + QString(serial).replace(QLatin1Char('/'), QLatin1Char('_'));
}

bool AdbManager::isKeptAwake(const QString &serial) const
{
    // "/timeout": a record from Kryu 0.4.1 and older, which kept the
    // originals here instead of on the device.
    return store().contains(awakeKey(serial) + QStringLiteral("/on"))
        || store().contains(awakeKey(serial) + QStringLiteral("/timeout"));
}

// Keep Awake keeps the device's own values on the device, in
// /data/local/tmp/kryu-awake.orig ("<stay_on_while_plugged_in> <timeout>"),
// so they come back whatever adb serial (USB, wireless) it shows up as.
// A watchdog there restores them by itself once Kryu's heartbeat
// (m_awakeBeat touching kryu-awake) stops for 30 s: cable pulled, Wi-Fi gone,
// Kryu closed, when adb can no longer reach the device. kryu-awake.log says
// what it did.
// ponytail: a device reboot kills the watchdog; Kryu restores on the next
// connection.
static const QString kAwake = QStringLiteral("d=/data/local/tmp/kryu-awake; ");
static const QString kAwakeStopWatchdog = QStringLiteral(
    "p=$(cat $d.pid 2>/dev/null); [ -n \"$p\" ] && grep -q kryu-awake /proc/$p/cmdline 2>/dev/null && kill $p; ");
// Used inside the watchdog's single quotes too: no ' here.
static const QString kAwakeRestore = QStringLiteral(
    "if [ -f $d.orig ]; then read s t < $d.orig; "
    "settings put global stay_on_while_plugged_in $s; settings put system screen_off_timeout $t; "
    "echo \"$(date) restored $s $t ($1)\" >> $d.log; fi; rm -f $d $d.pid $d.orig; ");

// First sight of a device: Keep Awake lasts one connection. Also covers a
// watchdog lost to a reboot, or Keep Awake left on under another serial.
void AdbManager::restoreAwake(const QString &serial)
{
    if (isKeptAwake(serial)) {
        setKeepAwake(serial, false);
        return;
    }
    runAdb({QStringLiteral("-s"), serial, QStringLiteral("shell"),
            kAwake + QStringLiteral("[ -f $d.orig ] || exit 0; p=$(cat $d.pid 2>/dev/null); "
                                    "[ -n \"$p\" ] && grep -q kryu-awake /proc/$p/cmdline 2>/dev/null && exit 0; "
                                    "set -- reconnect; ") + kAwakeRestore});
}

void AdbManager::setKeepAwake(const QString &serial, bool on)
{
    static const QRegularExpression number(QStringLiteral("^\\d+$"));
    const QString key = awakeKey(serial);
    if (!on) {
        // An old record's originals, for a device that has no .orig.
        const QString stay = store().value(key + QStringLiteral("/stayOn")).toString();
        const QString timeout = store().value(key + QStringLiteral("/timeout")).toString();
        QString legacy;
        if (number.match(stay).hasMatch() && number.match(timeout).hasMatch()
            && timeout.toLongLong() < 2147483647)
            legacy = QStringLiteral("[ -f $d.orig ] || echo '%1 %2' > $d.orig; ").arg(stay, timeout);
        runAdb({QStringLiteral("-s"), serial, QStringLiteral("shell"),
                kAwake + kAwakeStopWatchdog + legacy + QStringLiteral("set -- Kryu; ") + kAwakeRestore},
               [this, serial, key](const QString &) {
            store().remove(key);
            m_log->info(kLogSource, tr("%1 may sleep again (original settings restored).").arg(serial));
            emit keepAwakeChanged(serial);
        });
        return;
    }
    if (isKeptAwake(serial))
        return;
    const QString script = kAwake + kAwakeStopWatchdog + QStringLiteral(
        // Save the device's own values once. 2147483647 (and stay-on 7) is
        // Keep Awake itself, left by an older Kryu: not the device's own.
        "if [ ! -f $d.orig ]; then "
        "s=$(settings get global stay_on_while_plugged_in); t=$(settings get system screen_off_timeout); "
        "case \"$s\" in ''|*[!0-9]*|7) s=0;; esac; "
        "case \"$t\" in ''|*[!0-9]*|2147483647) t=60000;; esac; "
        "echo \"$s $t\" > $d.orig; fi; "
        // 7 = AC | USB | wireless; the timeout is Integer.MAX_VALUE ms.
        "svc power stayon true; settings put system screen_off_timeout 2147483647; touch $d; "
        // Own session (setsid, when the device has it): not killed with the
        // adb shell's process group when the cable is pulled.
        "$(command -v setsid) nohup sh -c 'd=/data/local/tmp/kryu-awake; echo $$ > $d.pid; "
        "while [ -e $d ] && [ $(( $(date +%s) - $(stat -c %Y $d) )) -lt 30 ]; do sleep 5; done; ")
        + kAwakeRestore + QStringLiteral("' kryu-awake watchdog >/dev/null 2>&1 &");
    runAdb({QStringLiteral("-s"), serial, QStringLiteral("shell"), script}, [this, serial, key](const QString &) {
        store().setValue(key + QStringLiteral("/on"), true);
        m_log->info(kLogSource, tr("%1 will stay awake until you turn Keep Awake off.").arg(serial));
        emit keepAwakeChanged(serial);
    });
}

QVariantMap AdbManager::skinLayout(const QString &skinPath) const
{
    QFile file(skinPath + QStringLiteral("/layout"));
    if (skinPath.isEmpty() || !file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    QStringList tokens;
    for (QString line : QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'))) {
        line = line.section(QLatin1Char('#'), 0, 0)
                   .replace(QLatin1Char('{'), QStringLiteral(" { "))
                   .replace(QLatin1Char('}'), QStringLiteral(" } "));
        tokens << line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    }
    int i = 0;
    const QVariantMap root = parseSkinBlock(tokens, i);
    const QVariantMap parts = root.value(QStringLiteral("parts")).toMap();
    const QVariantMap display = parts.value(QStringLiteral("device")).toMap().value(QStringLiteral("display")).toMap();
    const QVariantMap layouts = root.value(QStringLiteral("layouts")).toMap();
    if (display.isEmpty() || layouts.isEmpty())
        return {};
    // First layout (portrait, or landscape for tablets/TVs).
    const QVariantMap layout = layouts.contains(QStringLiteral("portrait"))
                                   ? layouts.value(QStringLiteral("portrait")).toMap()
                                   : layouts.first().toMap();
    QVariantMap result{{"width", layout.value(QStringLiteral("width")).toInt()},
                       {"height", layout.value(QStringLiteral("height")).toInt()},
                       {"displayWidth", display.value(QStringLiteral("width")).toInt()},
                       {"displayHeight", display.value(QStringLiteral("height")).toInt()}};
    for (auto it = layout.cbegin(); it != layout.cend(); ++it) {
        if (!it.key().startsWith(QLatin1String("part")))
            continue;
        const QVariantMap part = it.value().toMap();
        const QString name = part.value(QStringLiteral("name")).toString();
        const int x = part.value(QStringLiteral("x")).toInt();
        const int y = part.value(QStringLiteral("y")).toInt();
        if (name == QLatin1String("device")) {
            result.insert(QStringLiteral("displayX"), x);
            result.insert(QStringLiteral("displayY"), y);
            continue;
        }
        const QVariantMap art = parts.value(name).toMap();
        const QString bg = art.value(QStringLiteral("background")).toMap().value(QStringLiteral("image")).toString();
        const QString mask = art.value(QStringLiteral("foreground")).toMap().value(QStringLiteral("mask")).toString();
        if (!bg.isEmpty()) {
            result.insert(QStringLiteral("background"), QUrl::fromLocalFile(skinPath + QLatin1Char('/') + bg).toString());
            result.insert(QStringLiteral("backgroundX"), x);
            result.insert(QStringLiteral("backgroundY"), y);
        }
        if (!mask.isEmpty())
            result.insert(QStringLiteral("mask"), QUrl::fromLocalFile(skinPath + QLatin1Char('/') + mask).toString());
        // Older skins (Nexus era): an opaque background drawn *under* the
        // display, plus an "onion" glare layer drawn over it.
        const QString onion = art.value(QStringLiteral("onion")).toMap().value(QStringLiteral("image")).toString();
        if (!onion.isEmpty())
            result.insert(QStringLiteral("onion"), QUrl::fromLocalFile(skinPath + QLatin1Char('/') + onion).toString());
    }
    if (!result.contains(QStringLiteral("background")) || result.value(QStringLiteral("width")).toInt() <= 0)
        return {};
    // Modern art has a see-through display hole and goes over the screen;
    // older art (Nexus, Pixel 3...) is opaque there and goes under it.
    {
        const QImage art(QUrl(result.value(QStringLiteral("background")).toString()).toLocalFile());
        const QPoint center(result.value(QStringLiteral("displayX")).toInt() - result.value(QStringLiteral("backgroundX")).toInt()
                                + result.value(QStringLiteral("displayWidth")).toInt() / 2,
                            result.value(QStringLiteral("displayY")).toInt() - result.value(QStringLiteral("backgroundY")).toInt()
                                + result.value(QStringLiteral("displayHeight")).toInt() / 2);
        result.insert(QStringLiteral("artOverScreen"), art.valid(center) && qAlpha(art.pixel(center)) < 128);
    }
    return result;
}

void AdbManager::runCommand(const QString &serial, const QString &commandLine)
{
    if (m_console) {
        m_log->warning(kLogSource, tr("A command is still running."));
        return;
    }
    QStringList args = QProcess::splitCommand(commandLine.trimmed());
    if (!args.isEmpty() && (args.first() == QLatin1String("adb") || args.first().endsWith(QLatin1String("/adb"))))
        args.removeFirst();
    if (args.isEmpty())
        return;
    // Server-wide commands ignore -s; everything else targets the device.
    static const QStringList global = {QStringLiteral("devices"), QStringLiteral("connect"),
                                       QStringLiteral("disconnect"), QStringLiteral("pair"),
                                       QStringLiteral("version"), QStringLiteral("start-server"),
                                       QStringLiteral("kill-server"), QStringLiteral("mdns"),
                                       QStringLiteral("help")};
    if (!serial.isEmpty() && args.first() != QLatin1String("-s") && !global.contains(args.first()))
        args = QStringList{QStringLiteral("-s"), serial} + args;
    const QString adb = adbPath();
    if (adb.isEmpty()) {
        emit consoleOutput(tr("adb not found.\n"));
        return;
    }
    emit consoleCommand(QStringLiteral("adb ") + args.join(QLatin1Char(' ')));
    m_console = new QProcess(this);
    m_consoleDecoder.resetState();
    m_console->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_console, &QProcess::readyRead, this, [this] {
        emit consoleOutput(m_consoleDecoder(m_console->readAll()));
    });
    connect(m_console, &QProcess::finished, this, [this](int code) {
        emit consoleOutput(m_consoleDecoder(m_console->readAll()));
        emit consoleExit(code);
        m_console->deleteLater();
        m_console = nullptr;
        emit commandRunningChanged();
    });
    m_console->start(adb, args);
    emit commandRunningChanged();
}

void AdbManager::cancelCommand()
{
    if (m_console)
        m_console->kill(); // finished() cleans up
}

void AdbManager::stopEmulator(const QString &serial)
{
    if (!serial.startsWith(QLatin1String("emulator-")))
        return;
    setStopping(serial, true);
    // ponytail: fixed 60 s cap in case adb keeps listing a hung emulator.
    QTimer::singleShot(60000, this, [this, serial] { setStopping(serial, false); });
    runAdb({QStringLiteral("-s"), serial, QStringLiteral("emu"), QStringLiteral("kill")},
           [this, serial](const QString &) { m_log->info(kLogSource, tr("Stopping %1 …").arg(serial)); });
}

void AdbManager::setStopping(const QString &serial, bool on)
{
    if (m_stopping.contains(serial) == on)
        return;
    if (on)
        m_stopping.append(serial);
    else
        m_stopping.removeAll(serial);
    emit stoppingChanged();
}

QObject *AdbManager::createMirror()
{
    // Never polled (setActive is not called), so it only ever mirrors.
    return new AdbManager(m_settings, m_log, m_screens, this);
}

void AdbManager::releaseMirror(QObject *mirror)
{
    auto *m = qobject_cast<AdbManager *>(mirror);
    if (!m || m == this || m->parent() != this)
        return;
    m->stopMirror();
    m->deleteLater();
}

void AdbManager::reboot(const QString &serial, const QString &mode)
{
    QStringList args{QStringLiteral("-s"), serial, QStringLiteral("reboot")};
    if (mode == QLatin1String("recovery") || mode == QLatin1String("bootloader"))
        args << mode;
    runAdb(args, [this, serial](const QString &) { m_log->info(kLogSource, tr("Rebooting %1 …").arg(serial)); });
}

void AdbManager::installApk(const QString &serial, const QString &apkPath)
{
    m_log->info(kLogSource, tr("Installing %1 on %2 …").arg(QFileInfo(apkPath).fileName(), serial));
    runAdb({QStringLiteral("-s"), serial, QStringLiteral("install"), QStringLiteral("-r"), apkPath},
           [this, apkPath](const QString &) {
               m_log->info(kLogSource, tr("Installed %1.").arg(QFileInfo(apkPath).fileName()));
           }, 300000);
}

void AdbManager::dropFiles(const QString &serial, const QStringList &paths)
{
    const QString adb = adbPath();
    if (adb.isEmpty() || paths.isEmpty())
        return;
    struct Job { QStringList left; int installed = 0, copied = 0, failed = 0; };
    auto job = std::make_shared<Job>();
    job->left = paths;
    auto next = std::make_shared<std::function<void()>>();
    *next = [this, serial, adb, job, next]() {
        if (job->left.isEmpty()) {
            QStringList done;
            if (job->installed)
                done << tr("%n installed", nullptr, job->installed);
            if (job->copied)
                done << tr("%n copied to Download", nullptr, job->copied);
            if (job->failed)
                done << tr("%n failed (see Logs)", nullptr, job->failed);
            emit dropStatus(serial, done.join(QStringLiteral(" · ")), false, job->failed == 0);
            *next = nullptr; // breaks the cycle through the captured `next`
            return;
        }
        const QString path = job->left.takeFirst();
        const QString name = QFileInfo(path).fileName();
        const bool apk = path.endsWith(QLatin1String(".apk"), Qt::CaseInsensitive) && QFileInfo(path).isFile();
        emit dropStatus(serial, apk ? tr("Installing %1 …").arg(name) : tr("Copying %1 …").arg(name), true, true);
        m_log->info(kLogSource, apk ? tr("Installing %1 on %2 …").arg(name, serial)
                                    : tr("Copying %1 to %2 …").arg(name, serial));
        const QStringList args = apk
            ? QStringList{QStringLiteral("-s"), serial, QStringLiteral("install"), QStringLiteral("-r"), path}
            : QStringList{QStringLiteral("-s"), serial, QStringLiteral("push"), path, QStringLiteral("/sdcard/Download/")};
        auto *p = new QProcess(this);
        p->setProcessChannelMode(QProcess::MergedChannels);
        connect(p, &QProcess::finished, this, [this, p, apk, name, job, next](int code, QProcess::ExitStatus status) {
            const QString out = QString::fromUtf8(p->readAll()).trimmed();
            p->deleteLater();
            // `adb install` can exit 0 and still print "Failure [...]".
            const bool ok = code == 0 && status == QProcess::NormalExit && !out.contains(QLatin1String("Failure"));
            if (ok) {
                ++(apk ? job->installed : job->copied);
                m_log->info(kLogSource, apk ? tr("Installed %1.").arg(name) : tr("Copied %1 to Download.").arg(name));
            } else {
                ++job->failed;
                m_log->error(kLogSource, tr("%1: %2").arg(name, out));
            }
            (*next)();
        });
        p->start(adb, args);
        QTimer::singleShot(300000, p, &QProcess::kill); // as installApk(): a stuck device doesn't hang the queue
    };
    (*next)();
}

void AdbManager::screenshot(const QString &serial)
{
    const QString dir = m_settings->screenshotFolder();
    if (!QDir().mkpath(dir)) {
        m_log->error(kLogSource, tr("Cannot create the screenshot folder %1.").arg(dir));
        return;
    }
    const QString file = QStringLiteral("%1/%2-%3.png").arg(dir, QString(serial).replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]")), QStringLiteral("_")),
                                                            QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p, file, serial](int code) {
        const QByteArray png = p->readAllStandardOutput();
        p->deleteLater();
        QFile out(file);
        if (code != 0 || png.isEmpty() || !out.open(QIODevice::WriteOnly) || out.write(png) != png.size()) {
            m_log->error(kLogSource, tr("Screenshot failed."));
            return;
        }
        m_log->info(kLogSource, tr("Screenshot saved to %1").arg(file));
        emit screenshotSaved(serial, file);
    });
    p->start(adbPath(), {QStringLiteral("-s"), serial, QStringLiteral("exec-out"), QStringLiteral("screencap"),
                         QStringLiteral("-p")});
}

static bool validKey(const QString &key)
{
    static const QRegularExpression valid(QStringLiteral("^(KEYCODE_[A-Z0-9_]+|[0-9]+)$"));
    return valid.match(key).hasMatch();
}

static int keyCode(const QString &key)
{
    static const QHash<QString, int> codes = {
        {"KEYCODE_HOME", 3}, {"KEYCODE_BACK", 4}, {"KEYCODE_VOLUME_UP", 24}, {"KEYCODE_VOLUME_DOWN", 25},
        {"KEYCODE_POWER", 26}, {"KEYCODE_APP_SWITCH", 187}};
    return codes.value(key, key.toInt());
}

bool AdbManager::sendKey(const QString &serial, const QString &key, int action)
{
    if (m_emu && serial == m_mirrorSerial) {
        if (!m_emuKeys)
            return false; // keyUp sends it with adb
        static const QHash<QString, QString> names = {
            {"KEYCODE_HOME", "GoHome"}, {"KEYCODE_BACK", "GoBack"}, {"KEYCODE_VOLUME_UP", "AudioVolumeUp"},
            {"KEYCODE_VOLUME_DOWN", "AudioVolumeDown"}, {"KEYCODE_POWER", "Power"}, {"KEYCODE_APP_SWITCH", "AppSwitch"}};
        const QString name = names.value(key);
        if (name.isEmpty())
            return false;
        m_emu->key(name, action == 0 ? EmulatorGrpc::KeyDown : EmulatorGrpc::KeyUp);
        return true;
    }
    const int code = keyCode(key);
    if (!m_streamLive || serial != m_mirrorSerial || code <= 0)
        return false;
    QByteArray msg(14, '\0');
    msg[0] = 0; // INJECT_KEYCODE
    msg[1] = char(action); // 0 down, 1 up
    qToBigEndian<quint32>(code, msg.data() + 2);
    return sendControl(msg);
}

void AdbManager::keyEvent(const QString &serial, const QString &key)
{
    if (!validKey(key))
        return;
    // While streaming, inject through scrcpy's control socket (instant).
    if (sendKey(serial, key, 0)) {
        sendKey(serial, key, 1);
        return;
    }
    runAdb({QStringLiteral("-s"), serial, QStringLiteral("shell"), QStringLiteral("input"),
            QStringLiteral("keyevent"), key});
}

void AdbManager::keyDown(const QString &serial, const QString &key)
{
    if (validKey(key))
        sendKey(serial, key, 0); // without a stream, keyUp sends the whole press
}

void AdbManager::keyUp(const QString &serial, const QString &key, int heldMs)
{
    if (!validKey(key))
        return;
    if (sendKey(serial, key, 1))
        return;
    // Held like a real button: Android decides (power menu, assistant...).
    QStringList args{QStringLiteral("-s"), serial, QStringLiteral("shell"), QStringLiteral("input"),
                     QStringLiteral("keyevent")};
    if (heldMs >= 500)
        args << QStringLiteral("--longpress");
    runAdb(args << key);
}

void AdbManager::tap(const QString &serial, int x, int y)
{
    runAdb({QStringLiteral("-s"), serial, QStringLiteral("shell"), QStringLiteral("input"), QStringLiteral("tap"),
            QString::number(x), QString::number(y)});
}

void AdbManager::swipe(const QString &serial, int x1, int y1, int x2, int y2, int ms)
{
    runAdb({QStringLiteral("-s"), serial, QStringLiteral("shell"), QStringLiteral("input"), QStringLiteral("swipe"),
            QString::number(x1), QString::number(y1), QString::number(x2), QString::number(y2),
            QString::number(qBound(50, ms, 5000))});
}

void AdbManager::startMirror(const QString &serial)
{
    stopMirror();
    m_mirrorSerial = serial;
    if (startEmulatorStream(serial))
        return;
    // Smooth H.264 stream when scrcpy-server is available, else screencap.
    if (StreamDecoder::available() && !scrcpyServerPath().isEmpty() && !scrcpyVersion().isEmpty()) {
        m_mirrorMode = QStringLiteral("stream");
        emit mirroringChanged();
        startStream(serial);
    } else {
        m_mirrorMode = QStringLiteral("screencap");
        emit mirroringChanged();
        captureNext();
    }
}

// An emulator mirrors best through its own gRPC endpoint: frames straight
// from the emulator, no video encoding in the guest (scrcpy gets ~15 fps
// there, this the display's 60).
bool AdbManager::startEmulatorStream(const QString &serial)
{
    int port = 0;
    QByteArray token;
    if (m_noEmuStream.contains(serial) || !EmulatorGrpc::locate(serial, &port, &token, &m_emuKeys))
        return false;
    m_mirrorMode = QStringLiteral("stream");
    m_streamSerial = serial;
    m_emu = new EmulatorGrpc(port, token, this);
    emit mirroringChanged();
    connect(m_emu, &EmulatorGrpc::frame, this, [this](const QImage &img) {
        if (m_mirrorSerial.isEmpty())
            return;
        if (!m_streamLive) {
            m_streamLive = true;
            m_stats = {};
            m_statsTimer.start(1000);
            m_log->info(kLogSource, tr("Streaming the screen of %1 from the emulator.").arg(m_mirrorSerial));
            emit mirroringChanged();
        }
        m_frameArrived = m_frameReceived = monoMs();
        m_stats.received++;
        if (m_inputSent > 0) {
            m_stats.input += m_frameArrived - m_inputSent;
            m_stats.inputs++;
            m_inputSent = 0;
        }
        m_screens->store(m_mirrorSerial, img);
        emit frameReady(m_mirrorSerial, ++m_frame);
    });
    connect(m_emu, &EmulatorGrpc::closed, this, [this](const QString &why) {
        const QString serial = m_mirrorSerial;
        const bool wasLive = m_streamLive;
        stopStream();
        if (serial.isEmpty())
            return;
        m_log->warning(kLogSource, tr("Emulator screen stream stopped: %1").arg(why));
        // Never got going (old emulator, no gRPC): try scrcpy instead.
        if (!wasLive) {
            m_noEmuStream.insert(serial);
            m_mirrorSerial.clear();
            m_mirrorMode.clear();
            startMirror(serial);
        } else {
            stopMirror();
        }
    });
    m_emu->start();
    return true;
}

void AdbManager::stopMirror()
{
    if (m_mirrorSerial.isEmpty())
        return;
    m_mirrorSerial.clear();
    stopStream();
    if (m_capture) {
        m_capture->disconnect(this);
        m_capture->kill();
        m_capture->deleteLater();
        m_capture = nullptr;
    }
    emit mirroringChanged();
}

QString AdbManager::scrcpyServerPath() const
{
    const QString env = qEnvironmentVariable("SCRCPY_SERVER_PATH");
    if (!env.isEmpty() && QFileInfo::exists(env))
        return env;
    QStringList candidates;
    const QString exe = QStandardPaths::findExecutable(QStringLiteral("scrcpy"));
    if (!exe.isEmpty()) {
        const QDir bin = QFileInfo(exe).canonicalFilePath().isEmpty() ? QFileInfo(exe).dir()
                                                                      : QFileInfo(QFileInfo(exe).canonicalFilePath()).dir();
        candidates << bin.filePath(QStringLiteral("scrcpy-server"))                 // Windows zip
                   << bin.filePath(QStringLiteral("../share/scrcpy/scrcpy-server")); // prefix installs
    }
    candidates << QStringLiteral("/usr/share/scrcpy/scrcpy-server")
               << QStringLiteral("/usr/local/share/scrcpy/scrcpy-server")
               << QStringLiteral("/opt/homebrew/share/scrcpy/scrcpy-server");
    for (const QString &c : candidates)
        if (QFileInfo(c).isFile())
            return QFileInfo(c).absoluteFilePath();
    return {};
}

// The server refuses a client version other than its own, so ask the
// installed scrcpy ("scrcpy 5.1 <url>") once.
QString AdbManager::scrcpyVersion() const
{
    static QString cached;
    static bool done = false;
    if (done)
        return cached;
    done = true;
    const QString exe = QStandardPaths::findExecutable(QStringLiteral("scrcpy"));
    if (exe.isEmpty())
        return {};
    QProcess p;
    p.start(exe, {QStringLiteral("--version")});
    if (p.waitForFinished(5000))
        cached = QRegularExpression(QStringLiteral("^scrcpy\\s+(\\S+)"))
                     .match(QString::fromUtf8(p.readAllStandardOutput())).captured(1);
    return cached;
}

void AdbManager::startStream(const QString &serial)
{
    m_streamLive = false;
    m_streamSerial = serial;
    // Free local port for `adb forward`.
    {
        QTcpServer probe;
        probe.listen(QHostAddress::LocalHost, 0);
        m_forwardPort = probe.serverPort();
    }
    const QString scid = QString::number(QRandomGenerator::global()->bounded(0x7fffffff), 16);
    const QString jar = QStringLiteral("/data/local/tmp/kryu-scrcpy-server.jar");
    const QString version = scrcpyVersion();
    runAdb({QStringLiteral("-s"), serial, QStringLiteral("push"), scrcpyServerPath(), jar},
           [this, serial, scid, jar, version](const QString &) {
        if (serial != m_mirrorSerial)
            return;
        runAdb({QStringLiteral("-s"), serial, QStringLiteral("forward"),
                QStringLiteral("tcp:%1").arg(m_forwardPort), QStringLiteral("localabstract:scrcpy_%1").arg(scid.rightJustified(8, QLatin1Char('0')))},
               [this, serial, scid, jar, version](const QString &) {
            if (serial != m_mirrorSerial)
                return;
            m_server = new QProcess(this);
            m_server->setProcessChannelMode(QProcess::MergedChannels);
            connect(m_server, &QProcess::finished, this, [this, serial](int code) {
                const QString out = QString::fromUtf8(m_server ? m_server->readAll() : QByteArray()).trimmed();
                if (serial == m_mirrorSerial && m_mirrorMode == QLatin1String("stream"))
                    fallbackToScreencap(tr("scrcpy-server exited (%1): %2").arg(code).arg(out.right(300)));
            });
            m_server->start(adbPath(), {
                QStringLiteral("-s"), serial, QStringLiteral("shell"),
                QStringLiteral("CLASSPATH=%1").arg(jar), QStringLiteral("app_process"), QStringLiteral("/"),
                QStringLiteral("com.genymobile.scrcpy.Server"), version,
                QStringLiteral("scid=%1").arg(scid.rightJustified(8, QLatin1Char('0'))),
                QStringLiteral("log_level=warn"), QStringLiteral("tunnel_forward=true"),
                // Only the 12-byte packet headers (must follow raw_stream).
                QStringLiteral("raw_stream=true"), QStringLiteral("send_frame_meta=true"),
                QStringLiteral("audio=false"),
                QStringLiteral("control=true"), QStringLiteral("max_size=1280"),
                // Emulators encode in software on their vCPUs: a lighter
                // stream keeps the frame rate up.
                serial.startsWith(QLatin1String("emulator-")) ? QStringLiteral("video_bit_rate=4000000")
                                                              : QStringLiteral("video_bit_rate=8000000"),
                QStringLiteral("cleanup=true")});
            QTimer::singleShot(400, this, [this] { connectStream(0); });
        });
    }, 60000);
}

// The server listens once it is up; before that adb accepts and closes the
// connection at once. Retry until video bytes arrive.
void AdbManager::connectStream(int attempt)
{
    if (m_mirrorSerial.isEmpty() || m_mirrorMode != QLatin1String("stream"))
        return;
    if (attempt > 80) { // ~12 s: some phones take seconds to start the server
        fallbackToScreencap(tr("scrcpy-server did not accept the connection."));
        return;
    }
    for (QTcpSocket *s : {m_videoSock, m_controlSock}) {
        if (s) {
            s->disconnect(this);
            s->abort();
            s->deleteLater();
        }
    }
    m_videoSock = new QTcpSocket(this);
    m_controlSock = new QTcpSocket(this);
    // A refused connection fires both errorOccurred and disconnected: retry
    // once per attempt. (Retrying twice spawned parallel attempts that
    // aborted each other, closing the pair the server had just accepted,
    // so slow-starting phones fell back to screenshots.)
    const QTcpSocket *video = m_videoSock;
    const auto retry = [this, attempt, video] {
        if (m_streamLive || video != m_videoSock)
            return; // live, or a newer attempt already replaced this one
        m_videoSock->disconnect(this);
        QTimer::singleShot(150, this, [this, attempt] { connectStream(attempt + 1); });
    };
    connect(m_videoSock, &QTcpSocket::disconnected, this, [this, retry] {
        if (m_streamLive)
            fallbackToScreencap(tr("Screen stream closed."));
        else
            retry();
    });
    connect(m_videoSock, &QTcpSocket::errorOccurred, this, [retry] { retry(); });
    connect(m_videoSock, &QTcpSocket::readyRead, this, [this] {
        const QByteArray bytes = m_videoSock->readAll();
        if (!m_streamLive) {
            m_streamLive = true;
            m_decoder = new StreamDecoder;
            m_decoder->moveToThread(&m_decodeThread);
            connect(&m_decodeThread, &QThread::finished, m_decoder, &QObject::deleteLater);
            // Same path as screencap frames: image provider + frameReady.
            connect(m_decoder, &StreamDecoder::frameAvailable, this, [this] {
                const QImage img = m_decoder ? m_decoder->takeFrame(&m_frameArrived) : QImage();
                if (m_mirrorSerial.isEmpty() || img.isNull())
                    return;
                m_frameReceived = monoMs();
                m_stats.decode += m_frameReceived - m_frameArrived;
                m_stats.received++;
                // First frame whose bytes came after an input: the device's
                // response time (encode + USB/Wi-Fi included).
                if (m_inputSent > 0 && m_frameArrived > m_inputSent) {
                    m_stats.input += m_frameArrived - m_inputSent;
                    m_stats.inputs++;
                    m_inputSent = 0;
                }
                m_screens->store(m_mirrorSerial, img);
                emit frameReady(m_mirrorSerial, ++m_frame);
            });
            connect(m_decoder, &StreamDecoder::failed, this, [this](const QString &why) {
                fallbackToScreencap(tr("Video decoding failed: %1").arg(why));
            });
            connect(m_decoder, &StreamDecoder::closed, this, [this] {
                fallbackToScreencap(tr("Screen stream closed."));
            });
            m_decodeThread.start(QThread::HighestPriority);
            m_stats = {};
            m_statsTimer.start(1000);
            m_log->info(kLogSource, tr("Streaming the screen of %1.").arg(m_mirrorSerial));
            emit mirroringChanged();
            // Hand the socket to the decoder thread.
            m_decoder->push(bytes);
            QTcpSocket *sock = m_videoSock;
            m_videoSock = nullptr;
            sock->disconnect(this);
            sock->setParent(nullptr);
            sock->moveToThread(&m_decodeThread);
            StreamDecoder *d = m_decoder;
            QMetaObject::invokeMethod(d, [d, sock] { d->adopt(sock); });
            return;
        }
        m_decoder->push(bytes);
    });
    // Video first, then control: the order the server accepts them.
    m_videoSock->connectToHost(QHostAddress::LocalHost, m_forwardPort);
    connect(m_videoSock, &QTcpSocket::connected, this, [this] {
        m_controlSock->connectToHost(QHostAddress::LocalHost, m_forwardPort);
    });
    // Touch events are tiny; Nagle would hold each one back until the
    // previous was acknowledged, making drags stutter and lag.
    connect(m_controlSock, &QTcpSocket::connected, this, [this] {
        m_controlSock->setSocketOption(QAbstractSocket::LowDelayOption, 1);
    });
}

void AdbManager::stopStream()
{
    setScreenOff(false); // never leave the device dark
    m_streamLive = false;
    if (m_emu) {
        m_emu->disconnect(this);
        m_emu->deleteLater();
        m_emu = nullptr;
    }
    m_statsTimer.stop();
    m_inputSent = 0;
    m_statFps = 0;
    m_statLatency = -1;
    emit statsChanged();
    if (m_decoder) {
        m_decoder->disconnect(this);
        m_decodeThread.quit(); // deletes the decoder
        m_decodeThread.wait();
        m_decoder = nullptr;
    }
    for (QTcpSocket **s : {&m_videoSock, &m_controlSock}) {
        if (*s) {
            (*s)->disconnect(this);
            (*s)->abort();
            (*s)->deleteLater();
            *s = nullptr;
        }
    }
    if (m_server) {
        m_server->disconnect(this);
        m_server->kill();
        m_server->deleteLater();
        m_server = nullptr;
    }
    if (m_forwardPort) {
        // Best effort; the forward dies with the adb server anyway.
        QProcess::startDetached(adbPath(), {QStringLiteral("-s"), m_streamSerial, QStringLiteral("forward"), QStringLiteral("--remove"),
                                            QStringLiteral("tcp:%1").arg(m_forwardPort)});
        m_forwardPort = 0;
    }
}

void AdbManager::fallbackToScreencap(const QString &why)
{
    if (m_mirrorSerial.isEmpty() || m_mirrorMode != QLatin1String("stream"))
        return;
    m_log->warning(kLogSource, tr("%1 Falling back to screenshots.").arg(why));
    stopStream();
    m_mirrorMode = QStringLiteral("screencap");
    emit mirroringChanged();
    captureNext();
}

bool AdbManager::sendControl(const QByteArray &msg)
{
    if (!m_streamLive || !m_controlSock || m_controlSock->state() != QAbstractSocket::ConnectedState)
        return false;
    if (m_inputSent == 0)
        m_inputSent = monoMs();
    return m_controlSock->write(msg) == msg.size();
}

void AdbManager::touch(int action, int x, int y, int w, int h)
{
    if (action < 0 || action > 2 || w <= 0 || h <= 0)
        return;
    if (m_emu) {
        if (m_inputSent == 0)
            m_inputSent = monoMs();
        m_emu->touch(action, x, y, w, h);
        return;
    }
    if (!m_streamLive) { // screencap mode: taps only
        if (action == 1)
            tap(m_mirrorSerial, x * 1.0, y * 1.0);
        return;
    }
    // INJECT_TOUCH_EVENT, 32 bytes, big-endian.
    QByteArray msg(32, '\0');
    char *d = msg.data();
    d[0] = 2;
    d[1] = char(action);
    qToBigEndian<quint64>(quint64(-2), d + 2); // SC_POINTER_ID_GENERIC_FINGER
    qToBigEndian<qint32>(x, d + 10);
    qToBigEndian<qint32>(y, d + 14);
    qToBigEndian<quint16>(quint16(w), d + 18);
    qToBigEndian<quint16>(quint16(h), d + 20);
    qToBigEndian<quint16>(action == 1 ? 0 : 0xffff, d + 22); // pressure
    sendControl(msg);
}

void AdbManager::setInputMask(QObject *window, const QVariantList &rects)
{
    auto *w = qobject_cast<QWindow *>(window);
    if (!w)
        return;
    QRegion region;
    for (const QVariant &v : rects) {
        if (v.metaType() == QMetaType::fromType<QRectF>()) { // Qt.rect()
            region += v.toRectF().toAlignedRect();
            continue;
        }
        const QVariantMap r = v.toMap();
        region += QRect(qRound(r.value("x").toReal()), qRound(r.value("y").toReal()),
                        qRound(r.value("width").toReal()), qRound(r.value("height").toReal()));
    }
    w->setMask(region);
}

void AdbManager::setWindowIcon(QObject *window, const QString &path)
{
    auto *w = qobject_cast<QWindow *>(window);
    if (!w)
        return;
    // Render every size up to 512 (like the launcher icon), so the taskbar
    // and task switcher never upscale a small bitmap.
    QIcon icon;
    for (int size : {16, 22, 24, 32, 48, 64, 128, 256, 512}) {
        QImageReader reader(path);
        reader.setScaledSize(QSize(size, size));
        const QImage img = reader.read();
        if (!img.isNull())
            icon.addPixmap(QPixmap::fromImage(img));
    }
    w->setIcon(icon.isNull() ? QIcon(path) : icon);
}

void AdbManager::setWindowAppId(QObject *window, const QString &appId)
{
    if (auto *w = qobject_cast<QWindow *>(window)) {
        w->setProperty("_kryuAppId", appId);
        w->installEventFilter(this);
    }
}

bool AdbManager::eventFilter(QObject *watched, QEvent *event)
{
    // Qt takes the app-id from desktopFileName when a window is shown (its
    // Show event comes just before), so swap it in for that moment only.
    if (event->type() == QEvent::Show) {
        const QString appId = watched->property("_kryuAppId").toString();
        if (!appId.isEmpty() && QGuiApplication::desktopFileName() != appId) {
            const QString own = QGuiApplication::desktopFileName();
            QGuiApplication::setDesktopFileName(appId);
            QTimer::singleShot(0, this, [own] { QGuiApplication::setDesktopFileName(own); });
        }
    }
    return QObject::eventFilter(watched, event);
}

void AdbManager::scroll(int x, int y, int w, int h, qreal vertical, qreal horizontal)
{
    if (!m_streamLive || w <= 0 || h <= 0)
        return;
    if (m_emu) { // 120 per wheel notch, as Qt
        m_emu->wheel(x, y, w, h, qRound(horizontal * 120), qRound(vertical * 120));
        return;
    }
    // i16 fixed point in [-1, 1].
    const auto fp = [](qreal v) {
        v = qBound<qreal>(-1.0, v, 1.0);
        return qint16(v >= 1.0 ? 0x7fff : v * 0x8000);
    };
    QByteArray msg(21, '\0');
    char *d = msg.data();
    d[0] = 3; // INJECT_SCROLL_EVENT
    qToBigEndian<qint32>(x, d + 1);
    qToBigEndian<qint32>(y, d + 5);
    qToBigEndian<quint16>(quint16(w), d + 9);
    qToBigEndian<quint16>(quint16(h), d + 11);
    qToBigEndian<qint16>(fp(horizontal), d + 13);
    qToBigEndian<qint16>(fp(vertical), d + 15);
    sendControl(msg);
}

// ponytail: screencap PNG polling (~2-5 fps). Use scrcpy for smooth video.
void AdbManager::captureNext()
{
    if (m_mirrorSerial.isEmpty() || m_capture)
        return;
    const QString serial = m_mirrorSerial;
    m_capture = new QProcess(this);
    connect(m_capture, &QProcess::finished, this, [this, serial](int code) {
        const QByteArray png = m_capture->readAllStandardOutput();
        m_capture->deleteLater();
        m_capture = nullptr;
        if (serial != m_mirrorSerial)
            return;
        QImage img;
        if (code == 0 && img.loadFromData(png, "PNG")) {
            m_screens->store(serial, img);
            emit frameReady(serial, ++m_frame);
            captureNext();
        } else {
            m_log->error(kLogSource, tr("Screen capture of %1 failed; mirroring stopped.").arg(serial));
            stopMirror();
        }
    });
    m_capture->start(adbPath(), {QStringLiteral("-s"), serial, QStringLiteral("exec-out"),
                                 QStringLiteral("screencap"), QStringLiteral("-p")});
}

void AdbManager::rotate(const QString &serial, int direction)
{
    if (m_emu && serial == m_mirrorSerial) {
        // Turn the emulated device itself (its sensor), as Android Studio
        // does: the emulator then sends upright frames. Locking the display
        // rotation instead would show them sideways. Each "emu rotate" turns
        // it a quarter clockwise; left (direction > 0) is three of them.
        runAdb({QStringLiteral("-s"), serial, QStringLiteral("shell"),
                QStringLiteral("cmd window user-rotation free 2>/dev/null; settings put system accelerometer_rotation 1")},
               [this, serial, direction](const QString &) { turnEmulator(serial, direction > 0 ? 3 : 1); });
        return;
    }
    const int d = direction > 0 ? 1 : 3;
    runAdb({QStringLiteral("-s"), serial, QStringLiteral("shell"),
            QStringLiteral("r=$(cmd window user-rotation 2>/dev/null | grep -oE 'lock [0-3]' | cut -d' ' -f2); "
                           "[ -n \"$r\" ] || r=$(dumpsys window displays | grep -m1 -oE 'mRotation=[0-3]' | cut -d= -f2); "
                           "n=$(( (${r:-0} + %1) % 4 )); "
                           "cmd window user-rotation lock $n 2>/dev/null || "
                           "{ settings put system accelerometer_rotation 0; settings put system user_rotation $n; }; "
                           "echo rot=$n")
                .arg(d)},
           [this, serial](const QString &out) {
               const auto m = QRegularExpression(QStringLiteral("rot=([0-3])")).match(out);
               if (m.hasMatch())
                   emit rotationChanged(serial, m.captured(1).toInt());
           });
}

void AdbManager::turnEmulator(const QString &serial, int quarters)
{
    if (quarters > 0) {
        runAdb({QStringLiteral("-s"), serial, QStringLiteral("emu"), QStringLiteral("rotate")},
               [this, serial, quarters](const QString &) { turnEmulator(serial, quarters - 1); });
        return;
    }
    runAdb({QStringLiteral("-s"), serial, QStringLiteral("shell"),
            QStringLiteral("sleep 1; dumpsys input | grep -m1 -oE 'SurfaceOrientation: [0-3]'")},
           [this, serial](const QString &out) {
               if (!out.trimmed().isEmpty())
                   emit rotationChanged(serial, out.trimmed().right(1).toInt());
           });
}

void AdbManager::setScreenOff(bool off)
{
    if (off == m_screenOff || !m_streamLive)
        return;
    QByteArray msg(2, '\0');
    msg[0] = 10; // SET_DISPLAY_POWER
    msg[1] = off ? 0 : 1;
    if (!sendControl(msg))
        return;
    m_screenOff = off;
    m_wakefulness.clear();
    if (off)
        m_wakeWatch.start();
    else
        m_wakeWatch.stop();
    emit screenOffChanged();
}

void AdbManager::watchWakefulness()
{
    if (!m_screenOff || !m_streamLive)
        return m_wakeWatch.stop();
    runAdb({QStringLiteral("-s"), m_streamSerial, QStringLiteral("shell"),
            QStringLiteral("dumpsys power | grep -m1 -oE 'mWakefulness=[A-Za-z]+'")},
           [this](const QString &out) {
               const QString now = out.trimmed();
               if (!m_screenOff || now.isEmpty())
                   return;
               if (m_wakefulness.isEmpty()) {
                   m_wakefulness = now;
               } else if (now != m_wakefulness) { // slept or woke: Android owns the screen again
                   m_wakeWatch.stop();
                   m_screenOff = false;
                   emit screenOffChanged();
               }
           });
}

bool AdbManager::keyboard(int qtKey, int modifiers, const QString &text, bool down)
{
    if (!m_streamLive)
        return false;
    const bool chord = modifiers & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
    if (m_emu && m_emuKeys) {
        // ASCII text is typed as is; other keys by their W3C names. The
        // emulator types non-ASCII text as nothing.
        if (!chord && !text.isEmpty() && text.at(0).isPrint()) {
            if (down && text.at(0).unicode() < 0x7f)
                m_emu->text(text);
            return true;
        }
        static const QHash<int, QString> names = {
            {Qt::Key_Return, "Enter"}, {Qt::Key_Enter, "Enter"}, {Qt::Key_Backspace, "Backspace"},
            {Qt::Key_Delete, "Delete"}, {Qt::Key_Tab, "Tab"}, {Qt::Key_Escape, "Escape"},
            {Qt::Key_Left, "ArrowLeft"}, {Qt::Key_Up, "ArrowUp"}, {Qt::Key_Right, "ArrowRight"},
            {Qt::Key_Down, "ArrowDown"}, {Qt::Key_Home, "Home"}, {Qt::Key_End, "End"},
            {Qt::Key_PageUp, "PageUp"}, {Qt::Key_PageDown, "PageDown"},
            {Qt::Key_Control, "Control"}, {Qt::Key_Alt, "Alt"}};
        QString name = names.value(qtKey);
        if (name.isEmpty() && qtKey >= Qt::Key_A && qtKey <= Qt::Key_Z)
            name = QChar('a' + (qtKey - Qt::Key_A)); // Ctrl+A/C/V/X/Z
        else if (name.isEmpty() && qtKey >= Qt::Key_0 && qtKey <= Qt::Key_9)
            name = QChar('0' + (qtKey - Qt::Key_0));
        if (name.isEmpty())
            return false;
        m_emu->key(name, down ? EmulatorGrpc::KeyDown : EmulatorGrpc::KeyUp);
        return true;
    }
    // Printable text goes as text: the device's keyboard layout doesn't matter.
    if (!chord && !text.isEmpty() && text.at(0).isPrint()) {
        if (!down)
            return true;
        if (m_emu) {
            adbInput({QStringLiteral("text"), text});
            return true;
        }
        const QByteArray utf8 = text.toUtf8();
        QByteArray msg(5, '\0');
        msg[0] = 1; // INJECT_TEXT
        qToBigEndian<quint32>(utf8.size(), msg.data() + 1);
        return sendControl(msg + utf8);
    }
    static const QHash<int, int> keys = {
        {Qt::Key_Return, 66}, {Qt::Key_Enter, 66}, {Qt::Key_Backspace, 67}, {Qt::Key_Delete, 112},
        {Qt::Key_Tab, 61}, {Qt::Key_Escape, 111}, {Qt::Key_Space, 62},
        {Qt::Key_Left, 21}, {Qt::Key_Up, 19}, {Qt::Key_Right, 22}, {Qt::Key_Down, 20},
        {Qt::Key_Home, 122}, {Qt::Key_End, 123}, {Qt::Key_PageUp, 92}, {Qt::Key_PageDown, 93}};
    int code = keys.value(qtKey);
    if (!code && qtKey >= Qt::Key_A && qtKey <= Qt::Key_Z)
        code = 29 + (qtKey - Qt::Key_A); // KEYCODE_A..Z, for Ctrl+A/C/V/X/Z
    else if (!code && qtKey >= Qt::Key_0 && qtKey <= Qt::Key_9)
        code = 7 + (qtKey - Qt::Key_0);
    if (!code)
        return false;
    if (m_emu) { // ponytail: Shift/Alt dropped; only Ctrl chords (keycombination, Android 13+)
        if (down)
            adbInput(modifiers & Qt::ControlModifier
                         ? QStringList{QStringLiteral("keycombination"), QStringLiteral("113"), QString::number(code)}
                         : QStringList{QStringLiteral("keyevent"), QString::number(code)});
        return true;
    }
    quint32 meta = 0;
    if (modifiers & Qt::ShiftModifier)
        meta |= 0x41; // META_SHIFT_ON | LEFT
    if (modifiers & Qt::ControlModifier)
        meta |= 0x3000; // META_CTRL_ON | LEFT
    if (modifiers & Qt::AltModifier)
        meta |= 0x12; // META_ALT_ON | LEFT
    QByteArray msg(14, '\0');
    msg[0] = 0; // INJECT_KEYCODE
    msg[1] = char(down ? 0 : 1);
    qToBigEndian<quint32>(code, msg.data() + 2);
    qToBigEndian<quint32>(meta, msg.data() + 10); // after repeat (u32, 0)
    return sendControl(msg);
}

void AdbManager::adbInput(const QStringList &args)
{
    // Typed text joins the text still waiting, so fast typing stays one call.
    if (!args.isEmpty()) {
        if (args.first() == QLatin1String("text") && !m_inputQueue.isEmpty()
            && m_inputQueue.last().first() == QLatin1String("text"))
            m_inputQueue.last()[1] += args.at(1);
        else
            m_inputQueue.append(args);
    }
    if (m_inputBusy || m_inputQueue.isEmpty() || m_mirrorSerial.isEmpty())
        return;
    QStringList input = m_inputQueue.takeFirst();
    if (input.first() == QLatin1String("text")) // through the device's shell: quote, %s is a space
        input[1] = QLatin1Char('\'') + QString(input.at(1)).replace(QLatin1Char('\''), QLatin1String("'\\''")).replace(QLatin1Char(' '), QLatin1String("%s")) + QLatin1Char('\'');
    m_inputBusy = true;
    auto *p = new QProcess(this);
    auto next = [this, p] {
        p->deleteLater();
        m_inputBusy = false;
        adbInput({});
    };
    connect(p, &QProcess::finished, this, next);
    connect(p, &QProcess::errorOccurred, this, [next](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            next();
    });
    p->start(adbPath(), QStringList{QStringLiteral("-s"), m_mirrorSerial, QStringLiteral("shell"), QStringLiteral("input")} + input);
}

void AdbManager::setAudio(const QString &serial, bool on)
{
    if (on == m_audio.contains(serial))
        return;
    if (!on) {
        QProcess *p = m_audio.take(serial);
        p->disconnect(this);
        p->terminate();
        if (!p->waitForFinished(1500))
            p->kill();
        p->deleteLater();
        emit audioChanged(serial);
        return;
    }
    const QString scrcpy = QStandardPaths::findExecutable(QStringLiteral("scrcpy"));
    if (scrcpy.isEmpty()) {
        m_log->error(kLogSource, tr("Sound needs scrcpy. Install it from the Tools page or your package manager."));
        return;
    }
    // A second, audio-only scrcpy next to our video stream.
    auto *p = new QProcess(this);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("ADB"), adbPath());
    p->setProcessEnvironment(env);
    p->setProcessChannelMode(QProcess::MergedChannels);
    connect(p, &QProcess::finished, this, [this, p, serial](int code) {
        if (m_audio.value(serial) != p)
            return;
        m_audio.remove(serial);
        const QString out = QString::fromUtf8(p->readAll()).trimmed();
        m_log->warning(kLogSource, tr("Sound from %1 stopped (exit %2). Needs Android 11 or newer.%3")
                           .arg(serial).arg(code).arg(out.isEmpty() ? QString() : QStringLiteral("\n") + out.right(400)));
        p->deleteLater();
        emit audioChanged(serial);
    });
    m_audio.insert(serial, p);
    p->start(scrcpy, {QStringLiteral("-s"), serial, QStringLiteral("--no-video"), QStringLiteral("--no-control"),
                      QStringLiteral("--no-window")});
    m_log->info(kLogSource, tr("Playing sound from %1 on this computer.").arg(serial));
    emit audioChanged(serial);
}

void AdbManager::launchScrcpy(const QString &serial)
{
    const QString scrcpy = QStandardPaths::findExecutable(QStringLiteral("scrcpy"));
    if (scrcpy.isEmpty()) {
        m_log->error(kLogSource, tr("scrcpy not found. Install it from the Tools page or your package manager."));
        return;
    }
    // scrcpy finds adb through $ADB.
    QProcess p;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("ADB"), adbPath());
    p.setProcessEnvironment(env);
    p.setProgram(scrcpy);
    p.setArguments({QStringLiteral("-s"), serial});
    if (p.startDetached())
        m_log->info(kLogSource, tr("scrcpy started for %1.").arg(serial));
    else
        m_log->error(kLogSource, tr("Failed to start scrcpy."));
}

#include "adbmanager.moc"


void AdbManager::frameShown()
{
    if (!m_streamLive || m_frameArrived <= 0)
        return;
    const double age = monoMs() - m_frameArrived;
    m_stats.shown++;
    m_stats.display += age;
    m_stats.displayMax = qMax(m_stats.displayMax, age);
}

void AdbManager::publishStats()
{
    const Stats st = std::exchange(m_stats, Stats{});
    m_statFps = st.shown;
    m_statLatency = st.shown ? st.display / st.shown : -1;
    emit statsChanged();
    static const bool print = qEnvironmentVariableIntValue("KRYU_STREAM_STATS") > 0;
    if (!print)
        return;
    // One line per second, parsed by scripts/stream-latency.py.
    QTextStream(stdout) << "KRYU-STATS serial=" << m_mirrorSerial << " fps=" << st.shown
                        << " display_avg=" << (st.shown ? st.display / st.shown : -1)
                        << " display_max=" << st.displayMax
                        << " decode_avg=" << (st.received ? st.decode / st.received : -1)
                        << " input_avg=" << (st.inputs ? st.input / st.inputs : -1)
                        << " inputs=" << st.inputs << Qt::endl;
}

// ---- Emulator extended controls ----
// The console answers "OK", or "KO: <reason>" for a command it refused.

void AdbManager::runEmuCommands(const QString &serial, QList<QStringList> commands, const QString &doneText)
{
    if (commands.isEmpty()) {
        m_log->info(kLogSource, QStringLiteral("%1: %2").arg(serial, doneText));
        emit emulatorControlResult(serial, doneText, true);
        return;
    }
    const QStringList command = commands.takeFirst();
    runAdb(QStringList{QStringLiteral("-s"), serial, QStringLiteral("emu")} + command,
           [this, serial, commands, doneText, command](const QString &out) {
               const QString reply = out.trimmed();
               if (!reply.contains(QLatin1String("OK")) || reply.contains(QLatin1String("KO"))) {
                   const QString text = tr("The emulator refused \"%1\": %2")
                                            .arg(command.join(QLatin1Char(' ')),
                                                 reply.isEmpty() ? tr("no answer") : reply);
                   m_log->error(kLogSource, QStringLiteral("%1: %2").arg(serial, text));
                   emit emulatorControlResult(serial, text, false);
                   return;
               }
               runEmuCommands(serial, commands, doneText);
           },
           30000, [this, serial](const QString &out) {
               emit emulatorControlResult(serial, tr("adb failed: %1").arg(out.isEmpty() ? tr("no answer") : out), false);
           });
}

bool AdbManager::emuCommandAllowed(const QStringList &command, QString *why)
{
    // Sub-commands per console command that the extended controls use.
    static const QHash<QString, QStringList> allowed = {
        {QStringLiteral("geo"), {QStringLiteral("fix")}},
        {QStringLiteral("power"), {QStringLiteral("ac"), QStringLiteral("status"), QStringLiteral("present"),
                                   QStringLiteral("health"), QStringLiteral("capacity"), QStringLiteral("display")}},
        {QStringLiteral("network"), {QStringLiteral("speed"), QStringLiteral("delay"), QStringLiteral("status")}},
        {QStringLiteral("gsm"), {QStringLiteral("call"), QStringLiteral("accept"), QStringLiteral("cancel"),
                                 QStringLiteral("busy"), QStringLiteral("hold"), QStringLiteral("data"),
                                 QStringLiteral("voice"), QStringLiteral("signal-profile"), QStringLiteral("meter"),
                                 QStringLiteral("status"), QStringLiteral("list")}},
        {QStringLiteral("sms"), {QStringLiteral("send")}},
        {QStringLiteral("sensor"), {QStringLiteral("set"), QStringLiteral("get"), QStringLiteral("status")}},
        {QStringLiteral("finger"), {QStringLiteral("touch"), QStringLiteral("remove")}},
        {QStringLiteral("avd"), {QStringLiteral("snapshot")}},
    };
    static const QStringList snapshotOps = {QStringLiteral("list"), QStringLiteral("save"),
                                            QStringLiteral("load"), QStringLiteral("delete")};
    static const QRegularExpression snapshotName(QStringLiteral("^[A-Za-z0-9_.-]{1,64}$"));
    const auto no = [why](const QString &text) { if (why) *why = text; return false; };
    if (command.size() < 2 || !allowed.value(command[0]).contains(command[1]))
        return no(tr("Not an extended-controls command: %1").arg(command.join(QLatin1Char(' '))));
    // The console reads lines: a line break would start another command.
    for (const QString &word : command)
        if (word.isEmpty() || word.contains(QLatin1Char('\n')) || word.contains(QLatin1Char('\r')) || word.size() > 500)
            return no(tr("Leave out line breaks; at most 500 characters."));
    if (command[0] == QLatin1String("avd")) {
        if (command.size() < 3 || !snapshotOps.contains(command[2]))
            return no(tr("Not an extended-controls command: %1").arg(command.join(QLatin1Char(' '))));
        if (command[2] != QLatin1String("list") && (command.size() != 4 || !snapshotName.match(command[3]).hasMatch()))
            return no(tr("Snapshot names use letters, digits, dot, dash and underscore."));
    }
    return true;
}

void AdbManager::emulatorCommands(const QString &serial, const QVariantList &commands, const QString &doneText)
{
    if (!serial.startsWith(QLatin1String("emulator-")))
        return;
    QList<QStringList> list;
    for (const QVariant &v : commands) {
        const QStringList command = v.toStringList();
        QString why;
        if (!emuCommandAllowed(command, &why)) {
            emit emulatorControlResult(serial, why, false);
            return;
        }
        list.append(command);
    }
    runEmuCommands(serial, list, doneText);
}

void AdbManager::emulatorQuery(const QString &serial, const QStringList &command)
{
    if (!serial.startsWith(QLatin1String("emulator-")) || !emuCommandAllowed(command, nullptr))
        return;
    runAdb(QStringList{QStringLiteral("-s"), serial, QStringLiteral("emu")} + command,
           [this, serial, command](const QString &out) {
               emit emulatorQueryResult(serial, command.join(QLatin1Char(' ')), out);
           });
}

// GPX: <trkpt|rtept|wpt lat lon> with <ele> and <time>; KML: <coordinates>
// holding "lon,lat[,alt]" tuples.
QString AdbManager::playRoute(const QString &serial, const QString &path, double speed)
{
    stopRoute();
    QFile file(path);
    if (!serial.startsWith(QLatin1String("emulator-")) || !file.open(QIODevice::ReadOnly))
        return tr("Cannot read %1").arg(path);
    QList<RoutePoint> points;
    QXmlStreamReader xml(&file);
    RoutePoint *current = nullptr;
    while (!xml.atEnd()) {
        xml.readNext();
        if (!xml.isStartElement())
            continue;
        const QStringView name = xml.name();
        if (name == u"trkpt" || name == u"rtept" || name == u"wpt") {
            bool okLat = false, okLon = false;
            const double lat = xml.attributes().value(u"lat").toDouble(&okLat);
            const double lon = xml.attributes().value(u"lon").toDouble(&okLon);
            if (okLat && okLon) {
                points.append({lat, lon, 0, -1});
                current = &points.last();
            }
        } else if (name == u"ele" && current) {
            current->ele = xml.readElementText().toDouble();
        } else if (name == u"time" && current) {
            const QDateTime t = QDateTime::fromString(xml.readElementText(), Qt::ISODateWithMs);
            current->msec = t.isValid() ? t.toMSecsSinceEpoch() : -1;
        } else if (name == u"coordinates") {
            current = nullptr;
            const QStringList tuples = xml.readElementText().simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
            for (const QString &tuple : tuples) {
                const QStringList v = tuple.split(QLatin1Char(','));
                if (v.size() >= 2)
                    points.append({v[1].toDouble(), v[0].toDouble(), v.size() > 2 ? v[2].toDouble() : 0, -1});
            }
        }
    }
    if (xml.hasError() && points.isEmpty())
        return tr("Not a GPX or KML file: %1").arg(xml.errorString());
    if (points.isEmpty())
        return tr("No points in %1").arg(QFileInfo(path).fileName());
    m_route = points;
    m_routeAt = 0;
    m_routeSpeed = qBound(0.25, speed, 64.0);
    m_routeSerial = serial;
    routeStep();
    return {};
}

void AdbManager::routeStep()
{
    if (m_routeAt >= m_route.size()) {
        stopRoute();
        return;
    }
    const RoutePoint p = m_route[m_routeAt];
    runAdb({QStringLiteral("-s"), m_routeSerial, QStringLiteral("emu"), QStringLiteral("geo"), QStringLiteral("fix"),
            QString::number(p.lon, 'f', 6), QString::number(p.lat, 'f', 6), QString::number(p.ele, 'f', 1)});
    emit routeProgress(m_routeSerial, m_routeAt + 1, int(m_route.size()), true);
    ++m_routeAt;
    if (m_routeAt >= m_route.size()) {
        stopRoute();
        return;
    }
    // The file's own pace when both points have a time (capped at a minute), else one a second.
    const RoutePoint &next = m_route[m_routeAt];
    const qint64 gap = p.msec >= 0 && next.msec > p.msec ? qMin<qint64>(next.msec - p.msec, 60000) : 1000;
    m_routeTimer.start(int(qMax<double>(50, gap / m_routeSpeed)));
}

void AdbManager::stopRoute()
{
    m_routeTimer.stop();
    if (!m_routeSerial.isEmpty())
        emit routeProgress(m_routeSerial, m_routeAt, int(m_route.size()), false);
    m_routeSerial.clear();
    m_route.clear();
    m_routeAt = 0;
}
