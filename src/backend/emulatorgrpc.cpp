#include "emulatorgrpc.h"

#include <QDir>
#include <QRegularExpression>
#include <QHostAddress>
#include <QUrl>
#include <QStandardPaths>
#include <QtEndian>

// --- protobuf, just what these messages need -------------------------------

static void varint(QByteArray &out, quint64 v)
{
    do {
        quint8 c = v & 0x7f;
        v >>= 7;
        if (v)
            c |= 0x80;
        out.append(char(c));
    } while (v);
}

static void field(QByteArray &out, int number, qint64 value) // int32/enum
{
    if (!value)
        return; // proto3 default
    varint(out, quint64(number) << 3);
    varint(out, quint64(value)); // negatives: 10-byte two's complement, as protobuf does
}

static void field(QByteArray &out, int number, const QByteArray &bytes) // string/message
{
    varint(out, (quint64(number) << 3) | 2);
    varint(out, quint64(bytes.size()));
    out += bytes;
}

static quint64 readVarint(const char *&p, const char *end)
{
    quint64 v = 0;
    for (int shift = 0; p < end && shift < 64; shift += 7) {
        const quint8 c = quint8(*p++);
        v |= quint64(c & 0x7f) << shift;
        if (!(c & 0x80))
            break;
    }
    return v;
}

// Calls fn(number, varint value, bytes) for each field; skips fixed types.
template<typename Fn>
static void fields(const QByteArray &msg, Fn fn)
{
    const char *p = msg.constData(), *end = p + msg.size();
    while (p < end) {
        const quint64 key = readVarint(p, end);
        switch (key & 7) {
        case 0:
            fn(int(key >> 3), readVarint(p, end), QByteArray());
            break;
        case 2: {
            const qint64 len = qint64(readVarint(p, end));
            if (len < 0 || len > end - p)
                return;
            fn(int(key >> 3), 0, QByteArray::fromRawData(p, int(len)));
            p += len;
            break;
        }
        case 1: p += 8; break;
        case 5: p += 4; break;
        default: return;
        }
    }
}

// --- discovery ---------------------------------------------------------------

bool EmulatorGrpc::locate(const QString &serial, int *port, QByteArray *token, bool *keyboard)
{
    if (!serial.startsWith(QLatin1String("emulator-")))
        return false;
    const QString console = serial.mid(9);
    // Where the emulator writes pid_<pid>.ini for each running instance.
    QStringList dirs;
#if defined(Q_OS_WIN)
    dirs << qEnvironmentVariable("LOCALAPPDATA") + QStringLiteral("/Temp/avd/running");
#elif defined(Q_OS_MACOS)
    dirs << QDir::homePath() + QStringLiteral("/Library/Caches/TemporaryItems/avd/running");
#else
    if (qEnvironmentVariableIsSet("XDG_RUNTIME_DIR"))
        dirs << qEnvironmentVariable("XDG_RUNTIME_DIR") + QStringLiteral("/avd/running");
    dirs << QStringLiteral("/tmp/android-%1/avd/running").arg(qEnvironmentVariable("USER"));
#endif
    for (const QString &dir : std::as_const(dirs)) {
        const QStringList inis = QDir(dir).entryList({QStringLiteral("pid_*.ini")}, QDir::Files);
        for (const QString &name : inis) {
            QFile f(dir + QLatin1Char('/') + name);
            if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
                continue;
            QHash<QString, QString> v;
            while (!f.atEnd()) {
                const QString line = QString::fromUtf8(f.readLine()).trimmed();
                const int eq = line.indexOf(QLatin1Char('='));
                if (eq > 0)
                    v.insert(line.left(eq), line.mid(eq + 1));
            }
            if (v.value(QStringLiteral("port.serial")) != console)
                continue;
            *port = v.value(QStringLiteral("grpc.port")).toInt();
            *token = v.value(QStringLiteral("grpc.token")).toUtf8();
            if (keyboard) {
                QFile config(v.value(QStringLiteral("avd.dir")) + QStringLiteral("/config.ini"));
                *keyboard = config.open(QIODevice::ReadOnly | QIODevice::Text)
                            && QString::fromUtf8(config.readAll()).contains(QRegularExpression(QStringLiteral("^hw\\.keyboard\\s*=\\s*yes"), QRegularExpression::MultilineOption));
            }
            return *port > 0 && !token->isEmpty();
        }
    }
    return false;
}

// --- calls -------------------------------------------------------------------

EmulatorGrpc::EmulatorGrpc(int port, const QByteArray &token, QObject *parent)
    : QObject(parent)
    , m_port(port)
    , m_auth("Bearer " + token)
{
}

EmulatorGrpc::~EmulatorGrpc()
{
    m_sock.disconnect(this);
    m_sock.abort();
    if (m_pixels)
        m_mmap.unmap(m_pixels);
    m_mmap.remove();
}

// --- HTTP/2, just what gRPC on loopback needs ------------------------------
// Qt Network's HTTP/2 writes HEADERS and DATA apart without TCP_NODELAY, so
// each call waited ~40 ms for a delayed ACK: touch lagged. This writes a
// whole request at once on a no-delay socket. One connection: stream 1 is the
// screen, input calls follow one at a time on the next odd streams.

static QByteArray h2frame(quint8 type, quint8 flags, quint32 stream, const QByteArray &payload)
{
    QByteArray f(9, '\0');
    qToBigEndian<quint32>(quint32(payload.size()) << 8, f.data()); // 24-bit length
    f[3] = char(type);
    f[4] = char(flags);
    qToBigEndian<quint32>(stream & 0x7fffffff, f.data() + 5);
    return f + payload;
}

enum : quint8 { Data = 0, Headers = 1, RstStream = 3, Settings = 4, Ping = 6, GoAway = 7, WindowUpdate = 8 };
enum : quint8 { EndStream = 0x1, Ack = 0x1, EndHeaders = 0x4, Padded = 0x8 };

static QByteArray windowUpdate(quint32 stream, quint32 increment)
{
    QByteArray p(4, '\0');
    qToBigEndian<quint32>(increment & 0x7fffffff, p.data());
    return h2frame(WindowUpdate, 0, stream, p);
}

// HPACK: an integer with an n-bit prefix, then literal header fields
// ("without indexing", no Huffman): simple and always valid.
static void hpackInt(QByteArray &out, quint8 first, int bits, quint64 v)
{
    const quint64 max = (1u << bits) - 1;
    if (v < max) {
        out.append(char(first | v));
        return;
    }
    out.append(char(first | max));
    for (v -= max; v >= 128; v >>= 7)
        out.append(char((v & 0x7f) | 0x80));
    out.append(char(v));
}

static void hpackField(QByteArray &out, const QByteArray &name, const QByteArray &value)
{
    out.append('\0'); // literal without indexing, new name
    hpackInt(out, 0, 7, quint64(name.size()));
    out += name;
    hpackInt(out, 0, 7, quint64(value.size()));
    out += value;
}

static QByteArray grpcMessage(const QByteArray &message)
{
    QByteArray body(5, '\0'); // not compressed, big-endian length
    qToBigEndian<quint32>(quint32(message.size()), body.data() + 1);
    return body + message;
}

void EmulatorGrpc::request(quint32 stream, const char *method, const QByteArray &message)
{
    QByteArray h;
    hpackField(h, ":method", "POST");
    hpackField(h, ":scheme", "http");
    hpackField(h, ":path", QByteArray("/android.emulation.control.EmulatorController/") + method);
    hpackField(h, ":authority", "127.0.0.1:" + QByteArray::number(m_port));
    hpackField(h, "content-type", "application/grpc");
    hpackField(h, "te", "trailers");
    hpackField(h, "authorization", m_auth);
    m_sock.write(h2frame(Headers, EndHeaders, stream, h) + h2frame(Data, EndStream, stream, grpcMessage(message)));
}

void EmulatorGrpc::start()
{
    QByteArray format;
    field(format, 1, 1); // RGBA8888
#if !defined(Q_OS_WIN)
    // Frames land in a file we map: no pixels through gRPC. Sparse, so the
    // size (enough for 8K) costs nothing until written.
    // ponytail: Windows takes the pixels over gRPC (~200 MB/s on loopback);
    // a named shared-memory handle would spare that.
    m_mmap.setFileName(QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
                           .filePath(QStringLiteral("kryu-emulator-%1.rgba").arg(quintptr(this))));
    m_mmapSize = qint64(7680) * 4320 * 4;
    if (m_mmap.open(QIODevice::ReadWrite | QIODevice::Truncate) && m_mmap.resize(m_mmapSize))
        m_pixels = m_mmap.map(0, m_mmapSize);
    if (m_pixels) {
        QByteArray transport;
        field(transport, 1, 1); // MMAP
        field(transport, 2, QUrl::fromLocalFile(m_mmap.fileName()).toEncoded());
        field(format, 6, transport);
    }
#endif
    connect(&m_sock, &QTcpSocket::connected, this, [this, format] {
        m_sock.setSocketOption(QAbstractSocket::LowDelayOption, 1);
        QByteArray settings(6, '\0'); // SETTINGS_INITIAL_WINDOW_SIZE = 2^31 - 1
        qToBigEndian<quint16>(0x4, settings.data());
        qToBigEndian<quint32>(0x7fffffff, settings.data() + 2);
        m_sock.write(QByteArrayLiteral("PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n") + h2frame(Settings, 0, 0, settings)
                     + windowUpdate(0, 0x7fffffff - 65535));
        request(1, "streamScreenshot", format);
        sendNext();
    });
    connect(&m_sock, &QTcpSocket::readyRead, this, &EmulatorGrpc::readSocket);
    connect(&m_sock, &QTcpSocket::errorOccurred, this, [this] { end(m_sock.errorString()); });
    m_sock.connectToHost(QHostAddress::LocalHost, quint16(m_port));
}

void EmulatorGrpc::end(const QString &why)
{
    if (m_ended)
        return;
    m_ended = true;
    m_sock.disconnect(this);
    m_sock.abort();
    emit closed(why);
}

void EmulatorGrpc::readSocket()
{
    m_in += m_sock.readAll();
    bool frames = false;
    while (m_in.size() >= 9 && !m_ended) {
        const quint32 len = qFromBigEndian<quint32>(m_in.constData()) >> 8;
        if (quint32(m_in.size() - 9) < len)
            break;
        const quint8 type = quint8(m_in[3]), flags = quint8(m_in[4]);
        const quint32 stream = qFromBigEndian<quint32>(m_in.constData() + 5) & 0x7fffffff;
        QByteArray payload = m_in.mid(9, int(len));
        m_in.remove(0, 9 + int(len));
        switch (type) {
        case Data:
            if (flags & Padded && !payload.isEmpty()) // pad length, data, padding
                payload = payload.mid(1, payload.size() - 1 - quint8(payload[0]));
            m_unacked += len;
            if (stream == 1) {
                m_buffer += payload;
                frames = true;
            }
            break;
        case Settings:
            if (!(flags & Ack))
                m_sock.write(h2frame(Settings, Ack, 0, {}));
            break;
        case Ping:
            if (!(flags & Ack))
                m_sock.write(h2frame(Ping, Ack, 0, payload));
            break;
        case GoAway:
            return end(QStringLiteral("the emulator closed the connection"));
        default:
            break;
        }
        const bool streamEnd = type == RstStream || ((type == Data || type == Headers) && (flags & EndStream));
        if (streamEnd && stream == 1)
            return end(QStringLiteral("the emulator ended the stream"));
        if (streamEnd && stream == m_callStream) { // input call done: the next one
            m_callStream = 0;
            sendNext();
        }
    }
    // Give back what we read, so frames keep coming (connection and screen).
    if (m_unacked > (1 << 24)) {
        m_sock.write(windowUpdate(0, m_unacked) + windowUpdate(1, m_unacked));
        m_unacked = 0;
    }
    if (frames)
        readFrames();
}

void EmulatorGrpc::call(const char *method, const QByteArray &message, bool coalesce)
{
    // A finger move still waiting replaces the one before it: only where the
    // finger is now matters, and the queue never lags behind the mouse.
    if (coalesce && !m_queue.isEmpty() && m_queue.last().coalesce && qstrcmp(m_queue.last().method, method) == 0)
        m_queue.last().message = message;
    else
        m_queue.append({method, message, coalesce});
    sendNext();
}

void EmulatorGrpc::sendNext()
{
    if (m_callStream || m_queue.isEmpty() || m_sock.state() != QAbstractSocket::ConnectedState)
        return;
    const Call c = m_queue.takeFirst();
    m_callStream = m_nextStream;
    m_nextStream += 2;
    request(m_callStream, c.method, c.message);
}

void EmulatorGrpc::readFrames()
{
    QImage newest;
    while (m_buffer.size() >= 5) {
        const quint32 len = qFromBigEndian<quint32>(m_buffer.constData() + 1);
        if (quint32(m_buffer.size() - 5) < len)
            break;
        const QByteArray msg = m_buffer.mid(5, len);
        m_buffer.remove(0, 5 + int(len));
        // Image { format = 1 { width = 3, height = 4, rotation = 2 { rotation = 1 } }, image = 4 }
        int w = 0, h = 0, rotation = 0;
        QByteArray pixels;
        fields(msg, [&](int n, quint64 v, const QByteArray &b) {
            Q_UNUSED(v)
            if (n == 4)
                pixels = b;
            else if (n == 1)
                fields(b, [&](int fn, quint64 fv, const QByteArray &fb) {
                    if (fn == 3) w = int(fv);
                    else if (fn == 4) h = int(fv);
                    else if (fn == 2)
                        fields(fb, [&](int rn, quint64 rv, const QByteArray &) { if (rn == 1) rotation = int(rv); });
                });
        });
        if (w <= 0 || h <= 0)
            continue; // display off: an empty frame
        m_rotation = rotation;
        const qint64 bytes = qint64(w) * h * 4;
        if (pixels.size() >= bytes)
            newest = QImage(reinterpret_cast<const uchar *>(pixels.constData()), w, h, w * 4,
                            QImage::Format_RGBX8888).copy();
        else if (m_pixels && bytes <= m_mmapSize)
            newest = QImage(m_pixels, w, h, w * 4, QImage::Format_RGBX8888).copy();
    }
    // Only the newest of a burst is worth showing.
    if (!newest.isNull())
        emit frame(newest);
}

// Touch takes the panel's natural (portrait) pixels; frames come rotated.
QPoint EmulatorGrpc::toPanel(int x, int y, int w, int h) const
{
    switch (m_rotation) {
    case 1: return {h - 1 - y, x}; // landscape
    case 2: return {w - 1 - x, h - 1 - y};
    case 3: return {y, w - 1 - x};
    default: return {x, y};
    }
}

void EmulatorGrpc::touch(int action, int x, int y, int w, int h)
{
    const bool down = action != 1;
    const QPoint p = toPanel(x, y, w, h);
    QByteArray t;
    field(t, 1, p.x());
    field(t, 2, p.y());
    field(t, 4, down ? 1024 : 0); // pressure; 0 lifts the finger
    field(t, 7, 1);               // NEVER_EXPIRE: held until lifted
    QByteArray event;
    field(event, 1, t);
    call("sendTouch", event, action == 2);
}

void EmulatorGrpc::wheel(int x, int y, int w, int h, int dx, int dy)
{
    // The wheel scrolls where the mouse is: move it there first (no buttons).
    const QPoint p = toPanel(x, y, w, h);
    QByteArray move;
    field(move, 1, p.x());
    field(move, 2, p.y());
    call("sendMouse", move, true);
    QByteArray e;
    field(e, 1, dx);
    field(e, 2, dy);
    call("injectWheel", e); // client stream of one
}

void EmulatorGrpc::key(const QString &key, int type)
{
    QByteArray e;
    field(e, 2, type);
    field(e, 4, key.toUtf8());
    call("sendKey", e);
}

void EmulatorGrpc::text(const QString &text)
{
    QByteArray e;
    field(e, 5, text.toUtf8());
    call("sendKey", e);
}
