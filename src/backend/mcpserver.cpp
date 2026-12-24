#include "mcpserver.h"

#include "adbmanager.h"
#include "appsettings.h"
#include "avdmanager.h"
#include "envmanager.h"
#include "logmodel.h"
#include "sdkmanager.h"
#include "systeminfo.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QImage>
#include <QJsonDocument>
#include <QMetaObject>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#include <cstdio>
#include <iostream>
#include <string>
#include <thread>

namespace {
constexpr auto kLogSource = "mcp";
constexpr auto kProtocolVersion = "2024-11-05";
constexpr int kMaxHttpBodyBytes = 16 * 1024 * 1024;

bool constantTimeEquals(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != b.size())
        return false;
    unsigned char diff = 0;
    for (qsizetype i = 0; i < a.size(); ++i)
        diff |= static_cast<unsigned char>(a[i]) ^ static_cast<unsigned char>(b[i]);
    return diff == 0;
}

QJsonObject schemaProp(const QString &type, const QString &description, const QJsonArray &enumValues = {})
{
    QJsonObject obj;
    obj[QStringLiteral("type")] = type;
    obj[QStringLiteral("description")] = description;
    if (!enumValues.isEmpty())
        obj[QStringLiteral("enum")] = enumValues;
    return obj;
}

QJsonObject makeTool(const QString &name,
                     const QString &description,
                     const QJsonObject &properties = {},
                     const QJsonArray &required = {})
{
    QJsonObject schema;
    schema[QStringLiteral("type")] = QStringLiteral("object");
    schema[QStringLiteral("properties")] = properties;
    if (!required.isEmpty())
        schema[QStringLiteral("required")] = required;

    QJsonObject tool;
    tool[QStringLiteral("name")] = name;
    tool[QStringLiteral("description")] = description;
    tool[QStringLiteral("inputSchema")] = schema;
    return tool;
}

QString levelName(int level)
{
    switch (level) {
    case LogModel::DebugLevel: return QStringLiteral("debug");
    case LogModel::InfoLevel: return QStringLiteral("info");
    case LogModel::WarningLevel: return QStringLiteral("warning");
    case LogModel::ErrorLevel: return QStringLiteral("error");
    default: return QStringLiteral("info");
    }
}

int parseLevel(const QString &level)
{
    const QString l = level.trimmed().toLower();
    if (l == QLatin1String("debug")) return LogModel::DebugLevel;
    if (l == QLatin1String("info")) return LogModel::InfoLevel;
    if (l == QLatin1String("warn") || l == QLatin1String("warning")) return LogModel::WarningLevel;
    if (l == QLatin1String("error")) return LogModel::ErrorLevel;
    return -1;
}

bool isAllowedOrigin(const QByteArray &rawOrigin)
{
    const QUrl url = QUrl::fromEncoded(rawOrigin.trimmed(), QUrl::StrictMode);
    if (!url.isValid())
        return false;
    const QString scheme = url.scheme().toLower();
    if (scheme != QLatin1String("http") && scheme != QLatin1String("https"))
        return false;
    const QString host = url.host().toLower();
    return host == QLatin1String("localhost")
        || host == QLatin1String("127.0.0.1")
        || host == QLatin1String("::1");
}

bool isJsonContentType(const QByteArray &rawContentType)
{
    const QByteArray mediaType = rawContentType.split(';').first().trimmed().toLower();
    return mediaType == "application/json";
}

QString negotiateProtocolVersion(const QString &requested)
{
    static const QStringList kSupported = {
        QStringLiteral("2024-11-05"),
        QStringLiteral("2025-03-26"),
        QStringLiteral("2025-06-18")
    };
    return kSupported.contains(requested) ? requested : QString::fromLatin1(kProtocolVersion);
}

QString sanitizeFilePart(const QString &value)
{
    QString out = value;
    out.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]")), QStringLiteral("_"));
    return out.isEmpty() ? QStringLiteral("device") : out;
}

} // namespace

McpServer::McpServer(AppSettings *settings,
                     LogModel *log,
                     SdkManager *sdk,
                     AvdManager *avd,
                     AdbManager *adb,
                     EnvManager *env,
                     SystemInfo *sysInfo,
                     QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_log(log)
    , m_sdk(sdk)
    , m_avd(avd)
    , m_adb(adb)
    , m_env(env)
    , m_sysInfo(sysInfo)
{
    connect(&m_server, &QTcpServer::newConnection, this, &McpServer::onNewConnection);
    if (m_settings) {
        connect(m_settings, &AppSettings::mcpSettingsChanged, this, [this] {
            if (!m_stdioRunning && m_portOverride == 0 && m_hostOverride.isEmpty())
                syncFromSettings();
            else
                emit statusChanged();
        });
    }
}

McpServer::~McpServer()
{
    stopHttp();
}

bool McpServer::httpRunning() const
{
    return m_server.isListening();
}

QString McpServer::effectiveHost() const
{
    if (!m_hostOverride.trimmed().isEmpty())
        return m_hostOverride.trimmed();
    return m_settings ? m_settings->mcpBindAddress() : QStringLiteral("127.0.0.1");
}

int McpServer::effectivePort() const
{
    if (m_portOverride > 0)
        return qBound(1, m_portOverride, 65535);
    return m_settings ? m_settings->mcpPort() : 47821;
}

QString McpServer::effectiveApiKey() const
{
    if (m_hasApiKeyOverride)
        return m_apiKeyOverride;
    return m_settings ? m_settings->mcpApiKey() : QString();
}

QString McpServer::endpoint() const
{
    const QString host = m_server.isListening() ? m_server.serverAddress().toString() : effectiveHost();
    const QString displayHost = host.contains(QLatin1Char(':'))
                                    ? QStringLiteral("[%1]").arg(host)
                                    : host;
    const int port = m_server.isListening() ? m_server.serverPort() : effectivePort();
    return QStringLiteral("http://%1:%2/mcp").arg(displayHost).arg(port);
}

bool McpServer::verifyKey(const QString &provided) const
{
    const QString expected = effectiveApiKey();
    if (expected.isEmpty())
        return true;
    return constantTimeEquals(provided.toUtf8(), expected.toUtf8());
}

bool McpServer::verifyHttpAuth(const QHash<QByteArray, QByteArray> &headers) const
{
    const QString expected = effectiveApiKey();
    if (expected.isEmpty())
        return true;

    const QByteArray auth = headers.value("authorization").trimmed();
    if (auth.size() > 7 && auth.left(7).toLower() == "bearer ") {
        if (constantTimeEquals(auth.mid(7).trimmed(), expected.toUtf8()))
            return true;
    }
    const QByteArray apiKey = headers.value("x-api-key").trimmed();
    if (!apiKey.isEmpty() && constantTimeEquals(apiKey, expected.toUtf8()))
        return true;

    return false;
}

void McpServer::syncFromSettings()
{
    if (!m_settings)
        return;
    if (m_settings->mcpHttpEnabled()) {
        const QString wantHost = effectiveHost();
        const int wantPort = effectivePort();
        const bool sameHost = m_server.isListening() && m_server.serverAddress() == QHostAddress(wantHost);
        const bool samePort = m_server.isListening() && m_server.serverPort() == wantPort;
        if (sameHost && samePort) {
            emit statusChanged();
            return;
        }
        stopHttp();
        startHttp();
    } else {
        stopHttp();
    }
}

bool McpServer::startHttp()
{
    stopHttp();
    m_lastError.clear();

    const QString hostStr = effectiveHost();
    QHostAddress addr;
    if (hostStr == QLatin1String("localhost") || hostStr.isEmpty())
        addr = QHostAddress::LocalHost;
    else if (hostStr == QLatin1String("0.0.0.0"))
        addr = QHostAddress::AnyIPv4;
    else if (!addr.setAddress(hostStr)) {
        m_lastError = tr("Invalid bind address: %1").arg(hostStr);
        if (m_log) m_log->error(kLogSource, m_lastError);
        emit statusChanged();
        return false;
    }

    if (!addr.isLoopback() && effectiveApiKey().isEmpty()) {
        m_lastError = tr("Refusing to bind MCP HTTP server to non-loopback address %1 without an API key. Set --key, KRYU_MCP_KEY, or configure an API key in Settings.")
                          .arg(addr.toString());
        if (m_log) m_log->error(kLogSource, m_lastError);
        emit statusChanged();
        return false;
    }

    const int port = effectivePort();
    if (!m_server.listen(addr, static_cast<quint16>(port))) {
        m_lastError = tr("Failed to start MCP HTTP server on %1:%2 — %3")
                          .arg(addr.toString())
                          .arg(port)
                          .arg(m_server.errorString());
        if (m_log) m_log->error(kLogSource, m_lastError);
        emit statusChanged();
        return false;
    }

    if (m_log) {
        m_log->info(kLogSource, tr("MCP HTTP server listening at %1 (auth: %2)")
                                    .arg(endpoint(), authRequired() ? tr("API key required") : tr("none")));
    }
    emit statusChanged();
    return true;
}

void McpServer::stopHttp()
{
    if (!m_server.isListening()) {
        emit statusChanged();
        return;
    }
    for (auto it = m_buffers.begin(); it != m_buffers.end(); ++it) {
        if (QTcpSocket *sock = it.key()) {
            sock->disconnectFromHost();
            sock->deleteLater();
        }
    }
    m_buffers.clear();
    m_server.close();
    if (m_log)
        m_log->info(kLogSource, tr("MCP HTTP server stopped."));
    emit statusChanged();
}

bool McpServer::startStdio(const QString &providedKey)
{
    if (!verifyKey(providedKey)) {
        const QString msg = QStringLiteral("MCP access key required (set KRYU_MCP_KEY or pass --key).");
        fprintf(stderr, "error: %s\n", qPrintable(msg));
        fflush(stderr);
        return false;
    }

    m_stdioRunning = true;
    QPointer<McpServer> self(this);

    std::thread reader([self]() {
        std::string line;
        while (std::getline(std::cin, line)) {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line.empty())
                continue;
            const QByteArray raw = QByteArray::fromStdString(line);
            if (!self)
                break;
            QMetaObject::invokeMethod(self, [self, raw]() {
                if (!self)
                    return;
                QJsonParseError err;
                const QJsonDocument doc = QJsonDocument::fromJson(raw, &err);
                if (err.error != QJsonParseError::NoError || !doc.isObject()) {
                    const QByteArray out = QJsonDocument(rpcError(QJsonValue::Null, -32700, QStringLiteral("Parse error: ") + err.errorString()))
                                               .toJson(QJsonDocument::Compact);
                    fwrite(out.constData(), 1, static_cast<size_t>(out.size()), stdout);
                    fputc('\n', stdout);
                    fflush(stdout);
                    return;
                }
                self->handleMessage(doc.object(), [](const QJsonObject &response, bool isNotification) {
                    if (isNotification)
                        return;
                    const QByteArray out = QJsonDocument(response).toJson(QJsonDocument::Compact);
                    fwrite(out.constData(), 1, static_cast<size_t>(out.size()), stdout);
                    fputc('\n', stdout);
                    fflush(stdout);
                });
            }, Qt::QueuedConnection);
        }
        if (self) {
            QMetaObject::invokeMethod(self, [self]() {
                if (self) {
                    self->m_stdioRunning = false;
                    emit self->stdioClosed();
                }
            }, Qt::QueuedConnection);
        }
    });
    reader.detach();
    return true;
}

QString McpServer::stdioConfigJson() const
{
    QJsonObject server;
    server[QStringLiteral("command")] = QStringLiteral("kryu");
    server[QStringLiteral("args")] = QJsonArray{QStringLiteral("mcp")};
    if (authRequired()) {
        QJsonObject env;
        env[QStringLiteral("KRYU_MCP_KEY")] = effectiveApiKey();
        server[QStringLiteral("env")] = env;
    }
    QJsonObject servers;
    servers[QStringLiteral("kryu")] = server;
    QJsonObject root;
    root[QStringLiteral("mcpServers")] = servers;
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

QString McpServer::httpConfigJson() const
{
    QJsonObject server;
    server[QStringLiteral("url")] = endpoint();
    if (authRequired()) {
        QJsonObject headers;
        headers[QStringLiteral("Authorization")] = QStringLiteral("Bearer %1").arg(effectiveApiKey());
        server[QStringLiteral("headers")] = headers;
    }
    QJsonObject servers;
    servers[QStringLiteral("kryu")] = server;
    QJsonObject root;
    root[QStringLiteral("mcpServers")] = servers;
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

// ---------------- HTTP Server ----------------

void McpServer::onNewConnection()
{
    while (QTcpSocket *socket = m_server.nextPendingConnection()) {
        m_buffers.insert(socket, {});
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] { onSocketReadyRead(socket); });
        connect(socket, &QTcpSocket::disconnected, this, [this, socket] {
            m_buffers.remove(socket);
            socket->deleteLater();
        });
    }
}

void McpServer::onSocketReadyRead(QTcpSocket *socket)
{
    QByteArray &buf = m_buffers[socket];
    buf.append(socket->readAll());
    if (buf.size() > kMaxHttpBodyBytes + 65536) {
        sendHttpResponse(socket, 413, "Payload Too Large", "application/json",
                         R"({"jsonrpc":"2.0","id":null,"error":{"code":-32600,"message":"Request body too large"}})");
        buf.clear();
        return;
    }

    const qsizetype headerEnd = buf.indexOf("\r\n\r\n");
    if (headerEnd < 0)
        return;

    const QByteArray headerBlock = buf.left(headerEnd);
    const QList<QByteArray> lines = headerBlock.split('\n');
    if (lines.isEmpty())
        return;

    const QList<QByteArray> requestLine = lines.first().trimmed().split(' ');
    if (requestLine.size() < 2) {
        sendHttpResponse(socket, 400, "Bad Request", "application/json",
                         R"({"error":"Malformed HTTP request line"})");
        buf.clear();
        return;
    }
    const QByteArray method = requestLine.at(0).toUpper();
    QByteArray rawPath = requestLine.at(1);
    const qsizetype qIdx = rawPath.indexOf('?');
    if (qIdx >= 0)
        rawPath = rawPath.left(qIdx);

    QHash<QByteArray, QByteArray> headers;
    for (int i = 1; i < lines.size(); ++i) {
        const QByteArray line = lines.at(i).trimmed();
        const qsizetype colon = line.indexOf(':');
        if (colon > 0)
            headers.insert(line.left(colon).trimmed().toLower(), line.mid(colon + 1).trimmed());
    }

    bool okLen = false;
    const int contentLength = headers.value("content-length").toInt(&okLen);
    const int bodyLen = okLen ? qMax(0, contentLength) : 0;
    const qsizetype totalNeeded = headerEnd + 4 + bodyLen;
    if (buf.size() < totalNeeded)
        return; // wait for the rest of the body

    const QByteArray body = buf.mid(headerEnd + 4, bodyLen);
    buf.remove(0, totalNeeded);

    if (headers.contains("origin") && !isAllowedOrigin(headers.value("origin"))) {
        sendHttpResponse(socket, 403, "Forbidden", "application/json",
                         R"({"error":"Forbidden: Origin not allowed"})");
        return;
    }

    if (method == "GET" && rawPath == "/health") {
        QJsonObject health;
        health[QStringLiteral("status")] = QStringLiteral("ok");
        health[QStringLiteral("server")] = QStringLiteral("kryu");
        health[QStringLiteral("version")] = QStringLiteral(KRYU_VERSION);
        health[QStringLiteral("authRequired")] = authRequired();
        sendHttpResponse(socket, 200, "OK", "application/json",
                         QJsonDocument(health).toJson(QJsonDocument::Compact));
        return;
    }

    if (rawPath != "/mcp" && rawPath != "/") {
        sendHttpResponse(socket, 404, "Not Found", "application/json",
                         R"({"error":"Not found. Use POST /mcp"})");
        return;
    }

    if (!verifyHttpAuth(headers)) {
        QJsonObject errObj = rpcError(QJsonValue::Null, -32001, QStringLiteral("Unauthorized: invalid or missing MCP API key"));
        sendHttpResponse(socket, 401, "Unauthorized", "application/json",
                         QJsonDocument(errObj).toJson(QJsonDocument::Compact));
        return;
    }

    if (method != "POST") {
        sendHttpResponse(socket, 405, "Method Not Allowed", "application/json",
                         R"({"error":"Use POST /mcp"})");
        return;
    }

    if (!isJsonContentType(headers.value("content-type"))) {
        sendHttpResponse(socket, 415, "Unsupported Media Type", "application/json",
                         R"({"error":"Content-Type must be application/json"})");
        return;
    }

    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        QJsonObject errObj = rpcError(QJsonValue::Null, -32700, QStringLiteral("Parse error: ") + parseErr.errorString());
        sendHttpResponse(socket, 400, "Bad Request", "application/json",
                         QJsonDocument(errObj).toJson(QJsonDocument::Compact));
        return;
    }

    QPointer<QTcpSocket> sockPtr(socket);
    handleMessage(doc.object(), [this, sockPtr](const QJsonObject &response, bool isNotification) {
        if (!sockPtr)
            return;
        if (isNotification) {
            sendHttpResponse(sockPtr, 202, "Accepted", "application/json", {});
            return;
        }
        sendHttpResponse(sockPtr, 200, "OK", "application/json",
                         QJsonDocument(response).toJson(QJsonDocument::Compact));
    });
}

void McpServer::sendHttpResponse(QTcpSocket *socket,
                                 int statusCode,
                                 const QByteArray &statusText,
                                 const QByteArray &contentType,
                                 const QByteArray &body,
                                 const QString &sessionId)
{
    if (!socket || socket->state() != QAbstractSocket::ConnectedState)
        return;
    QByteArray resp;
    resp.append("HTTP/1.1 ");
    resp.append(QByteArray::number(statusCode));
    resp.append(' ');
    resp.append(statusText);
    resp.append("\r\n");
    resp.append("Content-Type: ");
    resp.append(contentType);
    resp.append("\r\n");
    resp.append("Content-Length: ");
    resp.append(QByteArray::number(body.size()));
    resp.append("\r\n");
    if (!sessionId.isEmpty()) {
        resp.append("Mcp-Session-Id: ");
        resp.append(sessionId.toUtf8());
        resp.append("\r\n");
    }
    resp.append("Connection: close\r\n\r\n");
    resp.append(body);
    socket->write(resp);
    socket->flush();
    socket->disconnectFromHost();
}

// ---------------- JSON-RPC / MCP ----------------

QJsonObject McpServer::rpcResult(const QJsonValue &id, const QJsonObject &result)
{
    QJsonObject obj;
    obj[QStringLiteral("jsonrpc")] = QStringLiteral("2.0");
    obj[QStringLiteral("id")] = id;
    obj[QStringLiteral("result")] = result;
    return obj;
}

QJsonObject McpServer::rpcError(const QJsonValue &id, int code, const QString &message)
{
    QJsonObject err;
    err[QStringLiteral("code")] = code;
    err[QStringLiteral("message")] = message;
    QJsonObject obj;
    obj[QStringLiteral("jsonrpc")] = QStringLiteral("2.0");
    obj[QStringLiteral("id")] = id;
    obj[QStringLiteral("error")] = err;
    return obj;
}

QJsonObject McpServer::toolText(const QString &text, bool isError)
{
    QJsonObject item;
    item[QStringLiteral("type")] = QStringLiteral("text");
    item[QStringLiteral("text")] = text;
    QJsonObject res;
    res[QStringLiteral("content")] = QJsonArray{item};
    res[QStringLiteral("isError")] = isError;
    return res;
}

QJsonObject McpServer::toolJson(const QJsonObject &obj, bool isError)
{
    return toolText(QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Indented)), isError);
}

QJsonObject McpServer::toolJson(const QJsonArray &arr, bool isError)
{
    return toolText(QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Indented)), isError);
}

void McpServer::handleMessage(const QJsonObject &msg, ReplyFn reply)
{
    ++m_requestCount;
    emit statusChanged();

    const QString method = msg.value(QStringLiteral("method")).toString();
    const bool hasId = msg.contains(QStringLiteral("id")) && !msg.value(QStringLiteral("id")).isUndefined();
    const QJsonValue id = msg.value(QStringLiteral("id"));
    const QJsonObject params = msg.value(QStringLiteral("params")).toObject();

    // Notifications (no id)
    if (!hasId || method.startsWith(QLatin1String("notifications/"))) {
        reply({}, true);
        return;
    }

    if (method == QLatin1String("initialize")) {
        QJsonObject serverInfo;
        serverInfo[QStringLiteral("name")] = QStringLiteral("kryu");
        serverInfo[QStringLiteral("version")] = QStringLiteral(KRYU_VERSION);
        QJsonObject caps;
        caps[QStringLiteral("tools")] = QJsonObject{};
        QJsonObject result;
        result[QStringLiteral("protocolVersion")] = negotiateProtocolVersion(
            params.value(QStringLiteral("protocolVersion")).toString());
        result[QStringLiteral("capabilities")] = caps;
        result[QStringLiteral("serverInfo")] = serverInfo;
        reply(rpcResult(id, result), false);
        return;
    }

    if (method == QLatin1String("ping")) {
        reply(rpcResult(id, QJsonObject{}), false);
        return;
    }

    if (method == QLatin1String("tools/list")) {
        QJsonObject result;
        result[QStringLiteral("tools")] = toolDefinitions();
        reply(rpcResult(id, result), false);
        return;
    }

    if (method == QLatin1String("tools/call")) {
        const QString name = params.value(QStringLiteral("name")).toString();
        const QJsonObject args = params.value(QStringLiteral("arguments")).toObject();
        callTool(name, args, id, reply);
        return;
    }

    reply(rpcError(id, -32601, QStringLiteral("Method not found: %1").arg(method)), false);
}

QJsonArray McpServer::toolDefinitions() const
{
    QJsonArray tools;

    tools.append(makeTool(
        QStringLiteral("screenshot"),
        QStringLiteral("Capture a screenshot from a connected Android device or emulator, save it to disk, and optionally return the base64 PNG image."),
        QJsonObject{
            {QStringLiteral("serial"), schemaProp(QStringLiteral("string"), QStringLiteral("Device serial (optional when only one device is online)."))},
            {QStringLiteral("path"), schemaProp(QStringLiteral("string"), QStringLiteral("Optional filename (no directory separators or '..') inside Kryu's screenshot folder."))},
            {QStringLiteral("include_image"), schemaProp(QStringLiteral("boolean"), QStringLiteral("Include base64 PNG image content in the response (default: true)."))}
        }));

    tools.append(makeTool(
        QStringLiteral("get_logs"),
        QStringLiteral("Get Kryu's activity log entries."),
        QJsonObject{
            {QStringLiteral("level"), schemaProp(QStringLiteral("string"), QStringLiteral("Filter by minimum or exact level."), QJsonArray{QStringLiteral("debug"), QStringLiteral("info"), QStringLiteral("warning"), QStringLiteral("error")})},
            {QStringLiteral("source"), schemaProp(QStringLiteral("string"), QStringLiteral("Filter by source (sdk, emulator, devices, tools, environment, app, mcp)."))},
            {QStringLiteral("search"), schemaProp(QStringLiteral("string"), QStringLiteral("Case-insensitive substring filter."))},
            {QStringLiteral("limit"), schemaProp(QStringLiteral("integer"), QStringLiteral("Max number of newest entries to return (default: 100)."))}
        }));

    tools.append(makeTool(
        QStringLiteral("clear_logs"),
        QStringLiteral("Clear Kryu's in-memory activity log.")));

    tools.append(makeTool(
        QStringLiteral("get_logcat"),
        QStringLiteral("Dump recent Android logcat output from a connected device."),
        QJsonObject{
            {QStringLiteral("serial"), schemaProp(QStringLiteral("string"), QStringLiteral("Device serial (optional when only one device is online)."))},
            {QStringLiteral("lines"), schemaProp(QStringLiteral("integer"), QStringLiteral("Number of log lines to return (default: 200)."))},
            {QStringLiteral("filter"), schemaProp(QStringLiteral("string"), QStringLiteral("Optional logcat filter spec, e.g. 'MyTag:D *:S'."))},
            {QStringLiteral("clear"), schemaProp(QStringLiteral("boolean"), QStringLiteral("Clear logcat buffer before/after reading (default: false)."))}
        }));

    tools.append(makeTool(
        QStringLiteral("get_settings"),
        QStringLiteral("Read all current Kryu application settings (API key value is masked as mcpApiKeySet).")));

    tools.append(makeTool(
        QStringLiteral("update_settings"),
        QStringLiteral("Update Kryu UI preference settings."),
        QJsonObject{
            {QStringLiteral("theme"), schemaProp(QStringLiteral("string"), QStringLiteral("Theme: '', 'light', or 'dark'."))},
            {QStringLiteral("language"), schemaProp(QStringLiteral("string"), QStringLiteral("UI language code ('' = system, 'en', 'id', etc.)."))},
            {QStringLiteral("fontFamily"), schemaProp(QStringLiteral("string"), QStringLiteral("UI font family ('' = system default)."))},
            {QStringLiteral("fileChooser"), schemaProp(QStringLiteral("string"), QStringLiteral("File chooser: 'system' or 'kryu'."))},
            {QStringLiteral("accent"), schemaProp(QStringLiteral("string"), QStringLiteral("Accent color '#rrggbb' or '' for system."))},
            {QStringLiteral("screenshotDir"), schemaProp(QStringLiteral("string"), QStringLiteral("Default folder for screenshots ('' = Pictures/Kryu)."))}
        }));

    tools.append(makeTool(
        QStringLiteral("list_devices"),
        QStringLiteral("List connected Android devices and emulators via adb.")));

    tools.append(makeTool(
        QStringLiteral("connect_device"),
        QStringLiteral("Connect to a wireless ADB device (host:port)."),
        QJsonObject{
            {QStringLiteral("address"), schemaProp(QStringLiteral("string"), QStringLiteral("Device host:port address."))}
        },
        QJsonArray{QStringLiteral("address")}));

    tools.append(makeTool(
        QStringLiteral("disconnect_device"),
        QStringLiteral("Disconnect an ADB device."),
        QJsonObject{
            {QStringLiteral("serial"), schemaProp(QStringLiteral("string"), QStringLiteral("Device serial or host:port."))}
        },
        QJsonArray{QStringLiteral("serial")}));

    tools.append(makeTool(
        QStringLiteral("install_apk"),
        QStringLiteral("Install an APK onto a connected Android device."),
        QJsonObject{
            {QStringLiteral("apk_path"), schemaProp(QStringLiteral("string"), QStringLiteral("Absolute path to the APK file."))},
            {QStringLiteral("serial"), schemaProp(QStringLiteral("string"), QStringLiteral("Device serial (optional when only one device is online)."))}
        },
        QJsonArray{QStringLiteral("apk_path")}));

    tools.append(makeTool(
        QStringLiteral("run_adb"),
        QStringLiteral("Run an adb command and return exitCode, stdout, and stderr."),
        QJsonObject{
            {QStringLiteral("args"), QJsonObject{{QStringLiteral("type"), QStringLiteral("array")}, {QStringLiteral("items"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}}}, {QStringLiteral("description"), QStringLiteral("Arguments to pass to adb.")}}},
            {QStringLiteral("serial"), schemaProp(QStringLiteral("string"), QStringLiteral("Optional device serial (prepends -s <serial>)."))},
            {QStringLiteral("timeout_ms"), schemaProp(QStringLiteral("integer"), QStringLiteral("Timeout in milliseconds (default: 30000)."))}
        },
        QJsonArray{QStringLiteral("args")}));

    tools.append(makeTool(
        QStringLiteral("device_input"),
        QStringLiteral("Send touch, swipe, keyevent, or text input to a connected Android device."),
        QJsonObject{
            {QStringLiteral("action"), schemaProp(QStringLiteral("string"), QStringLiteral("Input action."), QJsonArray{QStringLiteral("tap"), QStringLiteral("swipe"), QStringLiteral("key"), QStringLiteral("text")})},
            {QStringLiteral("serial"), schemaProp(QStringLiteral("string"), QStringLiteral("Device serial (optional when only one device is online)."))},
            {QStringLiteral("x"), schemaProp(QStringLiteral("integer"), QStringLiteral("X coordinate for tap."))},
            {QStringLiteral("y"), schemaProp(QStringLiteral("integer"), QStringLiteral("Y coordinate for tap."))},
            {QStringLiteral("x1"), schemaProp(QStringLiteral("integer"), QStringLiteral("Start X for swipe."))},
            {QStringLiteral("y1"), schemaProp(QStringLiteral("integer"), QStringLiteral("Start Y for swipe."))},
            {QStringLiteral("x2"), schemaProp(QStringLiteral("integer"), QStringLiteral("End X for swipe."))},
            {QStringLiteral("y2"), schemaProp(QStringLiteral("integer"), QStringLiteral("End Y for swipe."))},
            {QStringLiteral("ms"), schemaProp(QStringLiteral("integer"), QStringLiteral("Swipe duration in ms (default: 300)."))},
            {QStringLiteral("key"), schemaProp(QStringLiteral("string"), QStringLiteral("Keycode or name (e.g. HOME, BACK, ENTER, 26)."))},
            {QStringLiteral("text"), schemaProp(QStringLiteral("string"), QStringLiteral("Text to type."))}
        },
        QJsonArray{QStringLiteral("action")}));

    tools.append(makeTool(
        QStringLiteral("reboot_device"),
        QStringLiteral("Reboot a connected Android device."),
        QJsonObject{
            {QStringLiteral("serial"), schemaProp(QStringLiteral("string"), QStringLiteral("Device serial (optional when only one device is online)."))},
            {QStringLiteral("mode"), schemaProp(QStringLiteral("string"), QStringLiteral("Reboot target: '' (normal), 'recovery', or 'bootloader'."))}
        }));

    tools.append(makeTool(
        QStringLiteral("list_avds"),
        QStringLiteral("List configured Android Virtual Devices (AVDs).")));

    tools.append(makeTool(
        QStringLiteral("start_avd"),
        QStringLiteral("Launch an Android Virtual Device (emulator)."),
        QJsonObject{
            {QStringLiteral("name"), schemaProp(QStringLiteral("string"), QStringLiteral("AVD name."))},
            {QStringLiteral("headless"), schemaProp(QStringLiteral("boolean"), QStringLiteral("Run without an emulator window (default: false)."))},
            {QStringLiteral("cold_boot"), schemaProp(QStringLiteral("boolean"), QStringLiteral("Skip Quick Boot snapshot (default: false)."))}
        },
        QJsonArray{QStringLiteral("name")}));

    tools.append(makeTool(
        QStringLiteral("stop_avd"),
        QStringLiteral("Stop a running emulator by serial."),
        QJsonObject{
            {QStringLiteral("serial"), schemaProp(QStringLiteral("string"), QStringLiteral("Emulator serial, e.g. emulator-5554."))}
        },
        QJsonArray{QStringLiteral("serial")}));

    tools.append(makeTool(
        QStringLiteral("get_avd_config"),
        QStringLiteral("Read editable hardware/config.ini properties for an AVD."),
        QJsonObject{
            {QStringLiteral("name"), schemaProp(QStringLiteral("string"), QStringLiteral("AVD name."))}
        },
        QJsonArray{QStringLiteral("name")}));

    tools.append(makeTool(
        QStringLiteral("update_avd_config"),
        QStringLiteral("Update editable properties of an AVD's config.ini."),
        QJsonObject{
            {QStringLiteral("name"), schemaProp(QStringLiteral("string"), QStringLiteral("AVD name."))},
            {QStringLiteral("props"), QJsonObject{{QStringLiteral("type"), QStringLiteral("object")}, {QStringLiteral("description"), QStringLiteral("Key/value config properties to update.")}}}
        },
        QJsonArray{QStringLiteral("name"), QStringLiteral("props")}));

    tools.append(makeTool(
        QStringLiteral("create_avd"),
        QStringLiteral("Create an AVD (async; downloads the system image first if needed)."),
        QJsonObject{
            {QStringLiteral("name"), schemaProp(QStringLiteral("string"), QStringLiteral("AVD display name."))},
            {QStringLiteral("image"), schemaProp(QStringLiteral("string"), QStringLiteral("System image package, e.g. 'system-images;android-36;google_apis;x86_64'."))},
            {QStringLiteral("device"), schemaProp(QStringLiteral("string"), QStringLiteral("Device profile id (optional), e.g. 'pixel_6'."))},
            {QStringLiteral("density"), schemaProp(QStringLiteral("integer"), QStringLiteral("LCD density in dpi (optional), e.g. 500."))},
            {QStringLiteral("width"), schemaProp(QStringLiteral("integer"), QStringLiteral("LCD width in pixels (optional)."))},
            {QStringLiteral("height"), schemaProp(QStringLiteral("integer"), QStringLiteral("LCD height in pixels (optional)."))}
        },
        QJsonArray{QStringLiteral("name"), QStringLiteral("image")}));

    tools.append(makeTool(
        QStringLiteral("list_sdk_packages"),
        QStringLiteral("List Android SDK packages (installed, available, or updates)."),
        QJsonObject{
            {QStringLiteral("kind"), schemaProp(QStringLiteral("string"), QStringLiteral("Which list to return."), QJsonArray{QStringLiteral("installed"), QStringLiteral("available"), QStringLiteral("updates")})}
        }));

    tools.append(makeTool(
        QStringLiteral("install_sdk_packages"),
        QStringLiteral("Start installing one or more Android SDK packages asynchronously."),
        QJsonObject{
            {QStringLiteral("packages"), QJsonObject{{QStringLiteral("type"), QStringLiteral("array")}, {QStringLiteral("items"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}}}, {QStringLiteral("description"), QStringLiteral("Package paths, e.g. ['platforms/android-36'].")}}}
        },
        QJsonArray{QStringLiteral("packages")}));

    tools.append(makeTool(
        QStringLiteral("get_system_info"),
        QStringLiteral("Get host machine information (OS, CPU, RAM, GPU, SDK disk space, emulator acceleration).")));

    tools.append(makeTool(
        QStringLiteral("get_environment"),
        QStringLiteral("Get Android environment variables, PATH status, and detected JDKs.")));

    return tools;
}

void McpServer::callTool(const QString &name, const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    if (name == QLatin1String("screenshot")) return toolScreenshot(args, id, reply);
    if (name == QLatin1String("get_logs")) return toolGetLogs(args, id, reply);
    if (name == QLatin1String("clear_logs")) return toolClearLogs(id, reply);
    if (name == QLatin1String("get_logcat")) return toolGetLogcat(args, id, reply);
    if (name == QLatin1String("get_settings")) return toolGetSettings(id, reply);
    if (name == QLatin1String("update_settings")) return toolUpdateSettings(args, id, reply);
    if (name == QLatin1String("list_devices")) return toolListDevices(id, reply);
    if (name == QLatin1String("connect_device")) return toolConnectDevice(args, id, reply);
    if (name == QLatin1String("disconnect_device")) return toolDisconnectDevice(args, id, reply);
    if (name == QLatin1String("install_apk")) return toolInstallApk(args, id, reply);
    if (name == QLatin1String("run_adb")) return toolRunAdb(args, id, reply);
    if (name == QLatin1String("device_input")) return toolDeviceInput(args, id, reply);
    if (name == QLatin1String("reboot_device")) return toolRebootDevice(args, id, reply);
    if (name == QLatin1String("list_avds")) return toolListAvds(id, reply);
    if (name == QLatin1String("start_avd")) return toolStartAvd(args, id, reply);
    if (name == QLatin1String("stop_avd")) return toolStopAvd(args, id, reply);
    if (name == QLatin1String("get_avd_config")) return toolGetAvdConfig(args, id, reply);
    if (name == QLatin1String("update_avd_config")) return toolUpdateAvdConfig(args, id, reply);
    if (name == QLatin1String("create_avd")) return toolCreateAvd(args, id, reply);
    if (name == QLatin1String("list_sdk_packages")) return toolListSdkPackages(args, id, reply);
    if (name == QLatin1String("install_sdk_packages")) return toolInstallSdkPackages(args, id, reply);
    if (name == QLatin1String("get_system_info")) return toolGetSystemInfo(id, reply);
    if (name == QLatin1String("get_environment")) return toolGetEnvironment(id, reply);

    reply(rpcError(id, -32602, QStringLiteral("Unknown tool: %1").arg(name)), false);
}

QString McpServer::adbExecutable() const
{
    if (m_adb)
        return m_adb->adbPath();
    if (m_settings && m_settings->toolsSource() != QLatin1String("system")) {
        const QString p = m_settings->sdkPath() + QStringLiteral("/platform-tools/adb");
#ifdef Q_OS_WIN
        if (QFileInfo::exists(p + QStringLiteral(".exe")))
            return p + QStringLiteral(".exe");
#endif
        if (QFileInfo::exists(p))
            return p;
    }
    const QString found = QStandardPaths::findExecutable(QStringLiteral("adb"));
    return found.isEmpty() ? QStringLiteral("adb") : found;
}

void McpServer::runAdbProcess(
    const QStringList &args,
    int timeoutMs,
    std::function<void(int, const QByteArray &, const QByteArray &, bool)> done)
{
    auto *proc = new QProcess(this);
    auto *timer = new QTimer(proc);
    timer->setSingleShot(true);
    auto *finished = new bool(false);

    connect(timer, &QTimer::timeout, proc, [proc, finished, done] {
        if (*finished) return;
        *finished = true;
        proc->kill();
        done(-1, proc->readAllStandardOutput(), proc->readAllStandardError(), true);
        delete finished;
        proc->deleteLater();
    });

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [proc, timer, finished, done](int code, QProcess::ExitStatus) {
                if (*finished) return;
                *finished = true;
                timer->stop();
                done(code, proc->readAllStandardOutput(), proc->readAllStandardError(), false);
                delete finished;
                proc->deleteLater();
            });

    connect(proc, &QProcess::errorOccurred, this, [proc, timer, finished, done](QProcess::ProcessError err) {
        if (*finished) return;
        if (err == QProcess::FailedToStart) {
            *finished = true;
            timer->stop();
            done(-1, {}, proc->errorString().toUtf8(), false);
            delete finished;
            proc->deleteLater();
        }
    });

    timer->start(qBound(1000, timeoutMs, 300000));
    proc->start(adbExecutable(), args);
}

void McpServer::resolveSerial(const QString &requested,
                              std::function<void(const QString &, const QString &)> done)
{
    if (!requested.trimmed().isEmpty()) {
        done(requested.trimmed(), {});
        return;
    }
    runAdbProcess({QStringLiteral("devices")}, 10000, [done](int code, const QByteArray &out, const QByteArray &err, bool timedOut) {
        if (timedOut || code != 0) {
            done({}, QStringLiteral("Failed to list devices: %1").arg(QString::fromUtf8(err).trimmed()));
            return;
        }
        QStringList online;
        const QStringList lines = QString::fromUtf8(out).split('\n', Qt::SkipEmptyParts);
        for (int i = 1; i < lines.size(); ++i) {
            const QStringList parts = lines.at(i).trimmed().split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            if (parts.size() >= 2 && parts.at(1) == QLatin1String("device"))
                online.append(parts.at(0));
        }
        if (online.isEmpty()) {
            done({}, QStringLiteral("No online Android device or emulator is connected."));
            return;
        }
        if (online.size() > 1) {
            done({}, QStringLiteral("Multiple devices are online (%1); specify 'serial'.").arg(online.join(QStringLiteral(", "))));
            return;
        }
        done(online.first(), {});
    });
}

// ---------------- Tool Implementations ----------------

void McpServer::toolScreenshot(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    const QString requestedSerial = args.value(QStringLiteral("serial")).toString();
    const QString customPath = args.value(QStringLiteral("path")).toString().trimmed();
    const bool includeImage = args.contains(QStringLiteral("include_image"))
                                  ? args.value(QStringLiteral("include_image")).toBool(true)
                                  : true;

    resolveSerial(requestedSerial, [this, id, reply, customPath, includeImage](const QString &serial, const QString &err) {
        if (!err.isEmpty()) {
            reply(rpcResult(id, toolText(err, true)), false);
            return;
        }
        const QString dir = m_settings ? m_settings->screenshotFolder() : QDir::tempPath();
        if (!QDir().mkpath(dir)) {
            reply(rpcResult(id, toolText(QStringLiteral("Cannot create screenshot directory: %1").arg(dir), true)), false);
            return;
        }
        QString outFile;
        if (customPath.isEmpty()) {
            outFile = QStringLiteral("%1/%2-%3.png")
                          .arg(dir,
                               sanitizeFilePart(serial),
                               QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz")));
        } else {
            if (customPath.contains(QLatin1Char('/'))
                || customPath.contains(QLatin1Char('\\'))
                || customPath == QLatin1String(".")
                || customPath == QLatin1String("..")
                || customPath.contains(QStringLiteral(".."))) {
                reply(rpcResult(id, toolText(QStringLiteral("Invalid screenshot filename '%1': must be a plain filename inside %2.").arg(customPath, dir), true)), false);
                return;
            }
            const QString base = QDir(dir).canonicalPath();
            const QString candidate = QDir(base).filePath(customPath);
            if (base.isEmpty() || QFileInfo(candidate).absolutePath() != base) {
                reply(rpcResult(id, toolText(QStringLiteral("Invalid screenshot filename '%1': must resolve inside %2.").arg(customPath, dir), true)), false);
                return;
            }
            outFile = candidate;
        }

        runAdbProcess({QStringLiteral("-s"), serial, QStringLiteral("exec-out"), QStringLiteral("screencap"), QStringLiteral("-p")},
                      20000,
                      [this, id, reply, serial, outFile, includeImage](int code, const QByteArray &png, const QByteArray &stderrData, bool timedOut) {
                          if (timedOut || code != 0 || png.isEmpty()) {
                              reply(rpcResult(id, toolText(QStringLiteral("Screenshot failed: %1")
                                                               .arg(timedOut ? QStringLiteral("timed out")
                                                                             : QString::fromUtf8(stderrData).trimmed()),
                                                           true)),
                                    false);
                              return;
                          }
                          QFile f(outFile);
                          if (!f.open(QIODevice::WriteOnly) || f.write(png) != png.size()) {
                              reply(rpcResult(id, toolText(QStringLiteral("Failed to write screenshot to %1").arg(outFile), true)), false);
                              return;
                          }
                          f.close();
                          if (m_log)
                              m_log->info(kLogSource, tr("MCP screenshot saved to %1").arg(outFile));

                          QImage img;
                          img.loadFromData(png, "PNG");
                          QJsonObject meta;
                          meta[QStringLiteral("serial")] = serial;
                          meta[QStringLiteral("path")] = outFile;
                          meta[QStringLiteral("bytes")] = static_cast<int>(png.size());
                          if (!img.isNull()) {
                              meta[QStringLiteral("width")] = img.width();
                              meta[QStringLiteral("height")] = img.height();
                          }

                          QJsonArray content;
                          content.append(QJsonObject{
                              {QStringLiteral("type"), QStringLiteral("text")},
                              {QStringLiteral("text"), QString::fromUtf8(QJsonDocument(meta).toJson(QJsonDocument::Indented))}
                          });
                          if (includeImage) {
                              content.append(QJsonObject{
                                  {QStringLiteral("type"), QStringLiteral("image")},
                                  {QStringLiteral("data"), QString::fromLatin1(png.toBase64())},
                                  {QStringLiteral("mimeType"), QStringLiteral("image/png")}
                              });
                          }
                          QJsonObject result;
                          result[QStringLiteral("content")] = content;
                          result[QStringLiteral("isError")] = false;
                          reply(rpcResult(id, result), false);
                      });
    });
}

void McpServer::toolGetLogs(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    if (!m_log) {
        reply(rpcResult(id, toolText(QStringLiteral("Log model unavailable."), true)), false);
        return;
    }
    const int minLevel = parseLevel(args.value(QStringLiteral("level")).toString());
    const QString sourceFilter = args.value(QStringLiteral("source")).toString().trimmed().toLower();
    const QString search = args.value(QStringLiteral("search")).toString().trimmed().toLower();
    const int limit = qBound(1, args.value(QStringLiteral("limit")).toInt(100), 2000);

    QJsonArray entries;
    const int total = m_log->rowCount();
    for (int row = total - 1; row >= 0 && entries.size() < limit; --row) {
        const QModelIndex idx = m_log->index(row);
        const int lvl = m_log->data(idx, LogModel::LevelRole).toInt();
        const QString src = m_log->data(idx, LogModel::SourceRole).toString();
        const QString msg = m_log->data(idx, LogModel::MessageRole).toString();
        const QString time = m_log->data(idx, LogModel::TimeRole).toString();

        if (minLevel >= 0 && lvl < minLevel)
            continue;
        if (!sourceFilter.isEmpty() && src.toLower() != sourceFilter)
            continue;
        if (!search.isEmpty() && !msg.toLower().contains(search) && !src.toLower().contains(search))
            continue;

        entries.prepend(QJsonObject{
            {QStringLiteral("time"), time},
            {QStringLiteral("level"), levelName(lvl)},
            {QStringLiteral("source"), src},
            {QStringLiteral("message"), msg}
        });
    }

    reply(rpcResult(id, toolJson(QJsonObject{
        {QStringLiteral("total"), total},
        {QStringLiteral("returned"), entries.size()},
        {QStringLiteral("entries"), entries}
    })), false);
}

void McpServer::toolClearLogs(const QJsonValue &id, ReplyFn reply)
{
    if (!m_log) {
        reply(rpcResult(id, toolText(QStringLiteral("Log model unavailable."), true)), false);
        return;
    }
    m_log->clear();
    reply(rpcResult(id, toolText(QStringLiteral("Logs cleared."))), false);
}

void McpServer::toolGetLogcat(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    const QString requestedSerial = args.value(QStringLiteral("serial")).toString();
    const int lines = qBound(1, args.value(QStringLiteral("lines")).toInt(200), 5000);
    const QString filter = args.value(QStringLiteral("filter")).toString().trimmed();
    const bool clearAfter = args.value(QStringLiteral("clear")).toBool(false);

    resolveSerial(requestedSerial, [this, id, reply, lines, filter, clearAfter](const QString &serial, const QString &err) {
        if (!err.isEmpty()) {
            reply(rpcResult(id, toolText(err, true)), false);
            return;
        }
        QStringList cmdArgs{QStringLiteral("-s"), serial, QStringLiteral("logcat"), QStringLiteral("-d"), QStringLiteral("-t"), QString::number(lines)};
        if (!filter.isEmpty())
            cmdArgs.append(filter.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts));
        runAdbProcess(cmdArgs, 20000, [this, id, reply, serial, clearAfter](int code, const QByteArray &out, const QByteArray &stderrData, bool timedOut) {
            if (timedOut || code != 0) {
                reply(rpcResult(id, toolText(QStringLiteral("logcat failed: %1")
                                                 .arg(timedOut ? QStringLiteral("timed out") : QString::fromUtf8(stderrData).trimmed()),
                                             true)), false);
                return;
            }
            if (clearAfter)
                runAdbProcess({QStringLiteral("-s"), serial, QStringLiteral("logcat"), QStringLiteral("-c")}, 5000, [](int, const QByteArray &, const QByteArray &, bool) {});
            reply(rpcResult(id, toolText(QString::fromUtf8(out))), false);
        });
    });
}

void McpServer::toolGetSettings(const QJsonValue &id, ReplyFn reply)
{
    if (!m_settings) {
        reply(rpcResult(id, toolText(QStringLiteral("Settings unavailable."), true)), false);
        return;
    }
    QJsonObject obj;
    obj[QStringLiteral("sdkPath")] = m_settings->sdkPath();
    obj[QStringLiteral("javaHome")] = m_settings->javaHome();
    obj[QStringLiteral("cmdlineToolsUrl")] = m_settings->cmdlineToolsUrl();
    obj[QStringLiteral("theme")] = m_settings->theme();
    obj[QStringLiteral("language")] = m_settings->language();
    obj[QStringLiteral("fontFamily")] = m_settings->fontFamily();
    obj[QStringLiteral("toolsSource")] = m_settings->toolsSource();
    obj[QStringLiteral("installer")] = m_settings->installer();
    obj[QStringLiteral("miseDeclareOnly")] = m_settings->miseDeclareOnly();
    obj[QStringLiteral("channel")] = m_settings->channel();
    obj[QStringLiteral("fileChooser")] = m_settings->fileChooser();
    obj[QStringLiteral("accent")] = m_settings->accent();
    obj[QStringLiteral("screenshotDir")] = m_settings->screenshotDir();
    obj[QStringLiteral("screenshotFolderResolved")] = m_settings->screenshotFolder();
    obj[QStringLiteral("mcpHttpEnabled")] = m_settings->mcpHttpEnabled();
    obj[QStringLiteral("mcpPort")] = m_settings->mcpPort();
    obj[QStringLiteral("mcpBindAddress")] = m_settings->mcpBindAddress();
    obj[QStringLiteral("mcpApiKeySet")] = !m_settings->mcpApiKey().isEmpty();
    obj[QStringLiteral("mcpEndpoint")] = endpoint();
    obj[QStringLiteral("mcpHttpRunning")] = httpRunning();
    reply(rpcResult(id, toolJson(obj)), false);
}

void McpServer::toolUpdateSettings(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    if (!m_settings) {
        reply(rpcResult(id, toolText(QStringLiteral("Settings unavailable."), true)), false);
        return;
    }
    static const QStringList kAllowed = {
        QStringLiteral("theme"),
        QStringLiteral("language"),
        QStringLiteral("fontFamily"),
        QStringLiteral("fileChooser"),
        QStringLiteral("accent"),
        QStringLiteral("screenshotDir")
    };
    QStringList rejected;
    for (auto it = args.constBegin(); it != args.constEnd(); ++it) {
        if (!kAllowed.contains(it.key()))
            rejected.append(it.key());
    }
    if (!rejected.isEmpty()) {
        reply(rpcResult(id, toolText(QStringLiteral("Disallowed or unknown setting(s): %1. Only UI preferences (%2) can be changed via MCP.")
                                         .arg(rejected.join(QStringLiteral(", ")),
                                              kAllowed.join(QStringLiteral(", "))),
                                     true)),
              false);
        return;
    }

    QJsonArray updated;
    if (args.contains(QStringLiteral("theme"))) { m_settings->setTheme(args.value(QStringLiteral("theme")).toString()); updated.append(QStringLiteral("theme")); }
    if (args.contains(QStringLiteral("language"))) { m_settings->setLanguage(args.value(QStringLiteral("language")).toString()); updated.append(QStringLiteral("language")); }
    if (args.contains(QStringLiteral("fontFamily"))) { m_settings->setFontFamily(args.value(QStringLiteral("fontFamily")).toString()); updated.append(QStringLiteral("fontFamily")); }
    if (args.contains(QStringLiteral("fileChooser"))) { m_settings->setFileChooser(args.value(QStringLiteral("fileChooser")).toString()); updated.append(QStringLiteral("fileChooser")); }
    if (args.contains(QStringLiteral("accent"))) { m_settings->setAccent(args.value(QStringLiteral("accent")).toString()); updated.append(QStringLiteral("accent")); }
    if (args.contains(QStringLiteral("screenshotDir"))) { m_settings->setScreenshotDir(args.value(QStringLiteral("screenshotDir")).toString()); updated.append(QStringLiteral("screenshotDir")); }

    if (m_log && !updated.isEmpty())
        m_log->info(kLogSource, tr("MCP updated settings."));

    reply(rpcResult(id, toolJson(QJsonObject{
        {QStringLiteral("updated"), updated}
    })), false);
}

void McpServer::toolListDevices(const QJsonValue &id, ReplyFn reply)
{
    runAdbProcess({QStringLiteral("devices"), QStringLiteral("-l")}, 10000, [id, reply](int code, const QByteArray &out, const QByteArray &err, bool timedOut) {
        if (timedOut || code != 0) {
            reply(rpcResult(id, toolText(QStringLiteral("adb devices failed: %1").arg(QString::fromUtf8(err).trimmed()), true)), false);
            return;
        }
        QJsonArray devices;
        const QStringList lines = QString::fromUtf8(out).split('\n', Qt::SkipEmptyParts);
        for (int i = 1; i < lines.size(); ++i) {
            const QString line = lines.at(i).trimmed();
            if (line.isEmpty() || line.startsWith(QLatin1Char('*')))
                continue;
            const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            if (parts.size() < 2)
                continue;
            QJsonObject d;
            d[QStringLiteral("serial")] = parts.at(0);
            d[QStringLiteral("state")] = parts.at(1);
            d[QStringLiteral("emulator")] = parts.at(0).startsWith(QLatin1String("emulator-"));
            d[QStringLiteral("wireless")] = parts.at(0).contains(QLatin1Char(':'));
            for (int j = 2; j < parts.size(); ++j) {
                const int eq = parts.at(j).indexOf(QLatin1Char(':'));
                if (eq > 0)
                    d[parts.at(j).left(eq)] = parts.at(j).mid(eq + 1);
            }
            devices.append(d);
        }
        reply(rpcResult(id, toolJson(devices)), false);
    });
}

void McpServer::toolConnectDevice(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    const QString address = args.value(QStringLiteral("address")).toString().trimmed();
    if (address.isEmpty()) {
        reply(rpcResult(id, toolText(QStringLiteral("address is required."), true)), false);
        return;
    }
    runAdbProcess({QStringLiteral("connect"), address}, 15000, [id, reply](int code, const QByteArray &out, const QByteArray &err, bool timedOut) {
        const QString text = (QString::fromUtf8(out) + QString::fromUtf8(err)).trimmed();
        reply(rpcResult(id, toolText(timedOut ? QStringLiteral("adb connect timed out") : text, timedOut || code != 0)), false);
    });
}

void McpServer::toolDisconnectDevice(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    const QString serial = args.value(QStringLiteral("serial")).toString().trimmed();
    if (serial.isEmpty()) {
        reply(rpcResult(id, toolText(QStringLiteral("serial is required."), true)), false);
        return;
    }
    runAdbProcess({QStringLiteral("disconnect"), serial}, 10000, [id, reply](int code, const QByteArray &out, const QByteArray &err, bool timedOut) {
        const QString text = (QString::fromUtf8(out) + QString::fromUtf8(err)).trimmed();
        reply(rpcResult(id, toolText(timedOut ? QStringLiteral("adb disconnect timed out") : text, timedOut || code != 0)), false);
    });
}

void McpServer::toolInstallApk(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    const QString apkPath = args.value(QStringLiteral("apk_path")).toString().trimmed();
    if (apkPath.isEmpty() || !QFileInfo(apkPath).isFile()) {
        reply(rpcResult(id, toolText(QStringLiteral("APK file not found: %1").arg(apkPath), true)), false);
        return;
    }
    const QString requestedSerial = args.value(QStringLiteral("serial")).toString();
    resolveSerial(requestedSerial, [this, id, reply, apkPath](const QString &serial, const QString &err) {
        if (!err.isEmpty()) {
            reply(rpcResult(id, toolText(err, true)), false);
            return;
        }
        runAdbProcess({QStringLiteral("-s"), serial, QStringLiteral("install"), QStringLiteral("-r"), apkPath},
                      180000,
                      [id, reply](int code, const QByteArray &out, const QByteArray &stderrData, bool timedOut) {
                          const QString text = (QString::fromUtf8(out) + QString::fromUtf8(stderrData)).trimmed();
                          reply(rpcResult(id, toolText(timedOut ? QStringLiteral("APK install timed out") : text, timedOut || code != 0)), false);
                      });
    });
}

void McpServer::toolRunAdb(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    const QJsonArray argArr = args.value(QStringLiteral("args")).toArray();
    if (argArr.isEmpty()) {
        reply(rpcResult(id, toolText(QStringLiteral("args must be a non-empty array of strings."), true)), false);
        return;
    }
    QStringList cmdArgs;
    const QString serial = args.value(QStringLiteral("serial")).toString().trimmed();
    if (!serial.isEmpty()) {
        cmdArgs.append(QStringLiteral("-s"));
        cmdArgs.append(serial);
    }
    for (const QJsonValue &v : argArr)
        cmdArgs.append(v.toString());
    const int timeoutMs = args.value(QStringLiteral("timeout_ms")).toInt(30000);
    runAdbProcess(cmdArgs, timeoutMs, [id, reply](int code, const QByteArray &out, const QByteArray &err, bool timedOut) {
        QJsonObject res;
        res[QStringLiteral("exitCode")] = code;
        res[QStringLiteral("timedOut")] = timedOut;
        res[QStringLiteral("stdout")] = QString::fromUtf8(out);
        res[QStringLiteral("stderr")] = QString::fromUtf8(err);
        reply(rpcResult(id, toolJson(res, timedOut || code != 0)), false);
    });
}

void McpServer::toolDeviceInput(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    const QString action = args.value(QStringLiteral("action")).toString().trimmed().toLower();
    const QString requestedSerial = args.value(QStringLiteral("serial")).toString();
    resolveSerial(requestedSerial, [this, id, reply, action, args](const QString &serial, const QString &err) {
        if (!err.isEmpty()) {
            reply(rpcResult(id, toolText(err, true)), false);
            return;
        }
        QStringList cmdArgs{QStringLiteral("-s"), serial, QStringLiteral("shell"), QStringLiteral("input")};
        if (action == QLatin1String("tap")) {
            cmdArgs << QStringLiteral("tap")
                    << QString::number(args.value(QStringLiteral("x")).toInt())
                    << QString::number(args.value(QStringLiteral("y")).toInt());
        } else if (action == QLatin1String("swipe")) {
            cmdArgs << QStringLiteral("swipe")
                    << QString::number(args.value(QStringLiteral("x1")).toInt())
                    << QString::number(args.value(QStringLiteral("y1")).toInt())
                    << QString::number(args.value(QStringLiteral("x2")).toInt())
                    << QString::number(args.value(QStringLiteral("y2")).toInt())
                    << QString::number(args.value(QStringLiteral("ms")).toInt(300));
        } else if (action == QLatin1String("key")) {
            const QString key = args.value(QStringLiteral("key")).toString().trimmed();
            if (key.isEmpty()) {
                reply(rpcResult(id, toolText(QStringLiteral("key is required for action 'key'."), true)), false);
                return;
            }
            const QString keycode = (key.startsWith(QLatin1String("KEYCODE_")) || key.at(0).isDigit())
                                        ? key
                                        : (QStringLiteral("KEYCODE_") + key.toUpper());
            cmdArgs << QStringLiteral("keyevent") << keycode;
        } else if (action == QLatin1String("text")) {
            QString text = args.value(QStringLiteral("text")).toString();
            text.replace(QLatin1Char(' '), QStringLiteral("%s"));
            cmdArgs << QStringLiteral("text") << text;
        } else {
            reply(rpcResult(id, toolText(QStringLiteral("Unknown action: %1").arg(action), true)), false);
            return;
        }
        runAdbProcess(cmdArgs, 10000, [id, reply, action](int code, const QByteArray &, const QByteArray &errOut, bool timedOut) {
            if (timedOut || code != 0)
                reply(rpcResult(id, toolText(QStringLiteral("Input failed: %1").arg(QString::fromUtf8(errOut).trimmed()), true)), false);
            else
                reply(rpcResult(id, toolText(QStringLiteral("Sent %1 input.").arg(action))), false);
        });
    });
}

void McpServer::toolRebootDevice(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    const QString requestedSerial = args.value(QStringLiteral("serial")).toString();
    const QString mode = args.value(QStringLiteral("mode")).toString().trimmed();
    resolveSerial(requestedSerial, [this, id, reply, mode](const QString &serial, const QString &err) {
        if (!err.isEmpty()) {
            reply(rpcResult(id, toolText(err, true)), false);
            return;
        }
        QStringList cmdArgs{QStringLiteral("-s"), serial, QStringLiteral("reboot")};
        if (!mode.isEmpty())
            cmdArgs.append(mode);
        runAdbProcess(cmdArgs, 15000, [id, reply, serial, mode](int code, const QByteArray &, const QByteArray &errOut, bool timedOut) {
            if (timedOut || code != 0)
                reply(rpcResult(id, toolText(QStringLiteral("Reboot failed: %1").arg(QString::fromUtf8(errOut).trimmed()), true)), false);
            else
                reply(rpcResult(id, toolText(QStringLiteral("Rebooted %1%2.").arg(serial, mode.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(mode)))), false);
        });
    });
}

void McpServer::toolListAvds(const QJsonValue &id, ReplyFn reply)
{
    if (!m_avd) {
        reply(rpcResult(id, toolText(QStringLiteral("AVD manager unavailable."), true)), false);
        return;
    }
    m_avd->scanAvds();
    reply(rpcResult(id, toolJson(QJsonArray::fromVariantList(m_avd->avds()))), false);
}

void McpServer::toolStartAvd(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    if (!m_avd) {
        reply(rpcResult(id, toolText(QStringLiteral("AVD manager unavailable."), true)), false);
        return;
    }
    const QString name = args.value(QStringLiteral("name")).toString().trimmed();
    if (name.isEmpty()) {
        reply(rpcResult(id, toolText(QStringLiteral("name is required."), true)), false);
        return;
    }
    const bool headless = args.value(QStringLiteral("headless")).toBool(false);
    const bool coldBoot = args.value(QStringLiteral("cold_boot")).toBool(false);
    m_avd->scanAvds();
    QStringList validNames;
    bool exists = false;
    for (const QVariant &v : m_avd->avds()) {
        const QString avdName = v.toMap().value(QStringLiteral("name")).toString();
        validNames.append(avdName);
        if (avdName == name)
            exists = true;
    }
    if (!exists) {
        const QString hint = validNames.isEmpty()
                                 ? QStringLiteral("No AVDs are configured.")
                                 : QStringLiteral("Available AVDs: %1").arg(validNames.join(QStringLiteral(", ")));
        reply(rpcResult(id, toolText(QStringLiteral("Unknown AVD '%1'. %2").arg(name, hint), true)), false);
        return;
    }
    const bool ok = m_avd->launchAvd(name, headless, coldBoot);
    if (!ok) {
        reply(rpcResult(id, toolText(QStringLiteral("Failed to launch AVD '%1'. Check Kryu logs for details.").arg(name), true)), false);
        return;
    }
    reply(rpcResult(id, toolText(QStringLiteral("Launched AVD '%1'%2.").arg(name, headless ? QStringLiteral(" (headless)") : QString()))), false);
}

void McpServer::toolStopAvd(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    const QString serial = args.value(QStringLiteral("serial")).toString().trimmed();
    if (serial.isEmpty()) {
        reply(rpcResult(id, toolText(QStringLiteral("serial is required."), true)), false);
        return;
    }
    runAdbProcess({QStringLiteral("-s"), serial, QStringLiteral("emu"), QStringLiteral("kill")}, 10000,
                  [id, reply, serial](int code, const QByteArray &out, const QByteArray &err, bool timedOut) {
                      if (timedOut || code != 0)
                          reply(rpcResult(id, toolText(QStringLiteral("Failed to stop %1: %2").arg(serial, QString::fromUtf8(err).trimmed()), true)), false);
                      else
                          reply(rpcResult(id, toolText(QString::fromUtf8(out).trimmed().isEmpty()
                                                           ? QStringLiteral("Stopped emulator %1.").arg(serial)
                                                           : QString::fromUtf8(out).trimmed())), false);
                  });
}

void McpServer::toolGetAvdConfig(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    if (!m_avd) {
        reply(rpcResult(id, toolText(QStringLiteral("AVD manager unavailable."), true)), false);
        return;
    }
    const QString name = args.value(QStringLiteral("name")).toString().trimmed();
    if (name.isEmpty()) {
        reply(rpcResult(id, toolText(QStringLiteral("name is required."), true)), false);
        return;
    }
    const QString configPath = m_avd->avdPathFor(name) + QStringLiteral("/config.ini");
    if (!QFileInfo::exists(configPath)) {
        reply(rpcResult(id, toolText(QStringLiteral("AVD '%1' not found or missing config.ini (%2).").arg(name, configPath), true)), false);
        return;
    }
    const QVariantMap cfg = m_avd->avdConfig(name);
    if (cfg.isEmpty()) {
        reply(rpcResult(id, toolText(QStringLiteral("Failed to read config.ini for AVD '%1'.").arg(name), true)), false);
        return;
    }
    reply(rpcResult(id, toolJson(QJsonObject::fromVariantMap(cfg))), false);
}

void McpServer::toolUpdateAvdConfig(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    if (!m_avd) {
        reply(rpcResult(id, toolText(QStringLiteral("AVD manager unavailable."), true)), false);
        return;
    }
    const QString name = args.value(QStringLiteral("name")).toString().trimmed();
    const QJsonObject props = args.value(QStringLiteral("props")).toObject();
    if (name.isEmpty() || props.isEmpty()) {
        reply(rpcResult(id, toolText(QStringLiteral("name and non-empty props are required."), true)), false);
        return;
    }
    const bool ok = m_avd->updateAvdConfig(name, props.toVariantMap());
    reply(rpcResult(id, toolText(ok ? QStringLiteral("Updated AVD '%1' config.").arg(name)
                                    : QStringLiteral("Failed to update AVD '%1' config.").arg(name),
                                 !ok)), false);
}

void McpServer::toolCreateAvd(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    if (!m_avd) {
        reply(rpcResult(id, toolText(QStringLiteral("AVD manager unavailable."), true)), false);
        return;
    }
    const QString name = args.value(QStringLiteral("name")).toString().trimmed();
    const QString image = args.value(QStringLiteral("image")).toString().trimmed();
    if (name.isEmpty() || image.isEmpty()) {
        reply(rpcResult(id, toolText(QStringLiteral("name and image are required."), true)), false);
        return;
    }
    QVariantMap config;
    for (const char *k : {"width", "height", "density"}) {
        const int v = args.value(QLatin1String(k)).toInt();
        if (v > 0)
            config.insert(QLatin1String(k), v);
    }
    const QVariantMap spec{
        {QStringLiteral("name"), name},
        {QStringLiteral("image"), image},
        {QStringLiteral("device"), args.value(QStringLiteral("device")).toString().trimmed()},
        {QStringLiteral("config"), config}
    };
    m_avd->createVirtualDevice(spec);
    reply(rpcResult(id, toolText(QStringLiteral("Creating AVD '%1' with image %2… Poll list_avds to monitor.").arg(name, image))), false);
}

void McpServer::toolListSdkPackages(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    if (!m_sdk) {
        reply(rpcResult(id, toolText(QStringLiteral("SDK manager unavailable."), true)), false);
        return;
    }
    const QString kind = args.value(QStringLiteral("kind")).toString(QStringLiteral("installed")).toLower();
    QVariantList list;
    if (kind == QLatin1String("available")) list = m_sdk->available();
    else if (kind == QLatin1String("updates")) list = m_sdk->updates();
    else list = m_sdk->installed();
    reply(rpcResult(id, toolJson(QJsonArray::fromVariantList(list))), false);
}

void McpServer::toolInstallSdkPackages(const QJsonObject &args, const QJsonValue &id, ReplyFn reply)
{
    if (!m_sdk) {
        reply(rpcResult(id, toolText(QStringLiteral("SDK manager unavailable."), true)), false);
        return;
    }
    QStringList packages;
    for (const QJsonValue &v : args.value(QStringLiteral("packages")).toArray())
        if (!v.toString().trimmed().isEmpty())
            packages.append(v.toString().trimmed());
    if (packages.isEmpty()) {
        reply(rpcResult(id, toolText(QStringLiteral("packages must be a non-empty array."), true)), false);
        return;
    }
    m_sdk->installMany(packages);
    reply(rpcResult(id, toolText(QStringLiteral("Queued installation for: %1").arg(packages.join(QStringLiteral(", "))))), false);
}

void McpServer::toolGetSystemInfo(const QJsonValue &id, ReplyFn reply)
{
    if (!m_sysInfo) {
        reply(rpcResult(id, toolText(QStringLiteral("System info is only available when running the Kryu GUI."), true)), false);
        return;
    }
    reply(rpcResult(id, toolJson(QJsonObject::fromVariantMap(m_sysInfo->info()))), false);
}

void McpServer::toolGetEnvironment(const QJsonValue &id, ReplyFn reply)
{
    if (!m_env) {
        reply(rpcResult(id, toolText(QStringLiteral("Environment manager is only available when running the Kryu GUI."), true)), false);
        return;
    }
    QJsonObject obj;
    obj[QStringLiteral("variables")] = QJsonArray::fromVariantList(m_env->variables());
    obj[QStringLiteral("pathEntries")] = QJsonArray::fromVariantList(m_env->pathEntries());
    obj[QStringLiteral("shells")] = QJsonArray::fromVariantList(m_env->shells());
    obj[QStringLiteral("detectedJdks")] = QJsonArray::fromVariantList(m_env->detectJdks());
    obj[QStringLiteral("detectedJavaHome")] = m_env->detectJavaHome();
    reply(rpcResult(id, toolJson(obj)), false);
}
