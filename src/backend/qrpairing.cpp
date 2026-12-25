#include "qrpairing.h"

#include "adbmanager.h"
#include "logmodel.h"
#include "thirdparty/qrcodegen/qrcodegen.hpp"

#include <QProcess>
#include <QRandomGenerator>
#include <QRegularExpression>

namespace {
const QString kLogSource = QStringLiteral("devices");
constexpr int kPollMs = 1000;
constexpr qint64 kScanTimeoutMs = 3 * 60 * 1000; // the QR code stays up this long
constexpr qint64 kConnectTimeoutMs = 30 * 1000;

QString randomText(int length)
{
    static const char kChars[] = "abcdefghijkmnpqrstuvwxyz23456789"; // no look-alikes
    QString s;
    for (int i = 0; i < length; ++i)
        s += QLatin1Char(kChars[QRandomGenerator::system()->bounded(int(sizeof(kChars) - 1))]);
    return s;
}
} // namespace

QrPairing::QrPairing(AdbManager *adb, LogModel *log, QObject *parent)
    : QObject(parent), m_adb(adb), m_log(log)
{
    m_timer.setInterval(kPollMs);
    connect(&m_timer, &QTimer::timeout, this, &QrPairing::poll);
}

QString QrPairing::qrDataUrl(const QString &text, int *modules)
{
    using qrcodegen::QrCode;
    const QrCode qr = QrCode::encodeText(text.toUtf8().constData(), QrCode::Ecc::MEDIUM);
    const int border = 4, size = qr.getSize() + 2 * border;
    if (modules)
        *modules = size;
    QString path;
    for (int y = 0; y < qr.getSize(); ++y)
        for (int x = 0; x < qr.getSize(); ++x)
            if (qr.getModule(x, y))
                path += QStringLiteral("M%1,%2h1v1h-1z").arg(x + border).arg(y + border);
    const QString svg = QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 %1 %1\" "
                                       "shape-rendering=\"crispEdges\"><rect width=\"%1\" height=\"%1\" "
                                       "fill=\"#fff\"/><path d=\"%2\" fill=\"#000\"/></svg>")
                            .arg(size)
                            .arg(path);
    return QStringLiteral("data:image/svg+xml;base64,") + QString::fromLatin1(svg.toUtf8().toBase64());
}

QString QrPairing::findService(const QString &output, const QString &name, const QString &type,
                               const QString &host)
{
    // "<name>\t<type>.\t<host>:<port>", after a "List of discovered mdns services" line.
    static const QRegularExpression ws(QStringLiteral("\\s+"));
    for (const QString &line : output.split(QLatin1Char('\n'))) {
        const QStringList f = line.trimmed().split(ws, Qt::SkipEmptyParts);
        if (f.size() < 3 || !f.at(1).startsWith(type))
            continue;
        if (!name.isEmpty() && f.at(0) != name)
            continue;
        const QString address = f.at(2);
        if (!host.isEmpty() && address.section(QLatin1Char(':'), 0, -2) != host)
            continue;
        return address;
    }
    return {};
}

void QrPairing::start()
{
    cancel();
    // Android Studio's names start with "studio-"; any name works.
    m_name = QStringLiteral("kryu-") + randomText(8);
    m_password = randomText(10);
    m_host.clear();
    m_qrImage = qrDataUrl(QStringLiteral("WIFI:T:ADB;S:%1;P:%2;;").arg(m_name, m_password), &m_qrModules);
    m_since.start();
    m_timer.start();
    setState(QStringLiteral("waiting"));
}

void QrPairing::cancel()
{
    m_timer.stop();
    if (m_proc)
        m_proc->kill();
    m_qrImage.clear();
    setState({});
}

void QrPairing::setState(const QString &state, const QString &message)
{
    m_state = state;
    m_message = message;
    if (state == QLatin1String("done") || state == QLatin1String("failed"))
        m_timer.stop();
    emit changed();
}

void QrPairing::adb(const QStringList &args, const std::function<void(int, const QString &)> &done)
{
    const QString adb = m_adb->adbPath();
    if (adb.isEmpty())
        return setState(QStringLiteral("failed"), tr("adb not found. Install Platform-Tools from SDK Packages."));
    auto *p = new QProcess(this);
    m_proc = p;
    p->setProcessChannelMode(QProcess::MergedChannels);
    connect(p, &QProcess::finished, this, [p, done](int code, QProcess::ExitStatus status) {
        p->deleteLater();
        done(status == QProcess::NormalExit ? code : -1, QString::fromUtf8(p->readAll()));
    });
    p->start(adb, args);
    QTimer::singleShot(20000, p, &QProcess::kill);
}

void QrPairing::poll()
{
    if (m_proc) // the last adb call is still running
        return;
    const bool connecting = m_state == QLatin1String("connecting");
    if (m_state == QLatin1String("waiting") && m_since.elapsed() > kScanTimeoutMs)
        return setState(QStringLiteral("failed"), tr("No phone scanned the QR code. Start again to get a new one."));
    if (connecting && m_since.elapsed() > kConnectTimeoutMs) {
        // Paired all the same: the phone's Wireless debugging screen shows its address to Connect to.
        m_adb->refresh();
        return setState(QStringLiteral("done"), tr("Paired. If the phone isn't listed, use Connect with the address on its Wireless debugging screen."));
    }
    if (m_state != QLatin1String("waiting") && !connecting)
        return;

    adb({QStringLiteral("mdns"), QStringLiteral("services")}, [this, connecting](int code, const QString &out) {
        if (code != 0 || m_state != (connecting ? QLatin1String("connecting") : QLatin1String("waiting")))
            return;
        if (!connecting) {
            const QString address = findService(out, m_name, QStringLiteral("_adb-tls-pairing._tcp"));
            if (address.isEmpty())
                return;
            m_host = address.section(QLatin1Char(':'), 0, -2);
            setState(QStringLiteral("pairing"));
            m_log->info(kLogSource, tr("Pairing with %1 …").arg(address));
            adb({QStringLiteral("pair"), address, m_password}, [this](int code, const QString &out) {
                if (m_state != QLatin1String("pairing"))
                    return;
                if (code != 0 || !out.contains(QLatin1String("Successfully paired"))) {
                    m_log->error(kLogSource, out.trimmed());
                    return setState(QStringLiteral("failed"), out.trimmed());
                }
                m_log->info(kLogSource, out.trimmed());
                m_since.restart();
                setState(QStringLiteral("connecting"));
            });
            return;
        }
        const QString address = findService(out, {}, QStringLiteral("_adb-tls-connect._tcp"), m_host);
        if (address.isEmpty())
            return;
        adb({QStringLiteral("connect"), address}, [this, address](int, const QString &out) {
            if (m_state != QLatin1String("connecting"))
                return;
            // adb connect exits 0 even when it fails.
            if (out.contains(QLatin1String("connected to"))) {
                m_log->info(kLogSource, out.trimmed());
                m_adb->refresh();
                setState(QStringLiteral("done"), tr("Connected to %1.").arg(address));
            }
        });
    });
}
