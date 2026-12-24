#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTcpServer>
#include <QTcpSocket>
#include <functional>

class AdbManager;
class AppSettings;
class AvdManager;
class EnvManager;
class LogModel;
class SdkManager;
class SystemInfo;

// Model Context Protocol (MCP) server for Kryu.
// Supports both stdio (default via `kryu mcp`) and embedded HTTP transport
// (toggleable from Settings). Optional API key protects access when set.
class McpServer : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool httpRunning READ httpRunning NOTIFY statusChanged)
    Q_PROPERTY(QString endpoint READ endpoint NOTIFY statusChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY statusChanged)
    Q_PROPERTY(int requestCount READ requestCount NOTIFY statusChanged)
    Q_PROPERTY(bool authRequired READ authRequired NOTIFY statusChanged)

public:
    using ReplyFn = std::function<void(const QJsonObject &response, bool isNotification)>;

    McpServer(AppSettings *settings,
              LogModel *log,
              SdkManager *sdk = nullptr,
              AvdManager *avd = nullptr,
              AdbManager *adb = nullptr,
              EnvManager *env = nullptr,
              SystemInfo *sysInfo = nullptr,
              QObject *parent = nullptr);
    ~McpServer() override;

    bool httpRunning() const;
    QString endpoint() const;
    QString lastError() const { return m_lastError; }
    int requestCount() const { return m_requestCount; }
    bool authRequired() const { return !effectiveApiKey().isEmpty(); }

    // Overrides used by `kryu mcp --host ... --port ... --key ...`.
    void setHostOverride(const QString &host) { m_hostOverride = host; }
    void setPortOverride(int port) { m_portOverride = port; }
    void setApiKeyOverride(const QString &key, bool active)
    {
        m_apiKeyOverride = key;
        m_hasApiKeyOverride = active;
        emit statusChanged();
    }

    // Start/stop HTTP transport based on AppSettings (for GUI app).
    Q_INVOKABLE void syncFromSettings();
    Q_INVOKABLE bool startHttp();
    Q_INVOKABLE void stopHttp();

    // Run MCP over stdin/stdout (blocks event loop until EOF when exec() runs).
    // Returns false if API key check fails at startup.
    bool startStdio(const QString &providedKey = QString());

    // Ready-to-copy MCP client config snippets.
    Q_INVOKABLE QString stdioConfigJson() const;
    Q_INVOKABLE QString httpConfigJson() const;

signals:
    void statusChanged();
    void stdioClosed();

private:
    QString effectiveHost() const;
    int effectivePort() const;
    QString effectiveApiKey() const;
    bool verifyKey(const QString &provided) const;
    bool verifyHttpAuth(const QHash<QByteArray, QByteArray> &headers) const;

    // HTTP handling
    void onNewConnection();
    void onSocketReadyRead(QTcpSocket *socket);
    void sendHttpResponse(QTcpSocket *socket,
                          int statusCode,
                          const QByteArray &statusText,
                          const QByteArray &contentType,
                          const QByteArray &body,
                          const QString &sessionId = QString());

    // JSON-RPC / MCP handling
    void handleMessage(const QJsonObject &msg, ReplyFn reply);
    QJsonArray toolDefinitions() const;
    void callTool(const QString &name,
                  const QJsonObject &args,
                  const QJsonValue &id,
                  ReplyFn reply);

    // Helper: pick explicit serial or single online device via `adb devices`.
    void resolveSerial(const QString &requested,
                       std::function<void(const QString &serial, const QString &error)> done);
    void runAdbProcess(const QStringList &args,
                       int timeoutMs,
                       std::function<void(int exitCode, const QByteArray &stdoutData, const QByteArray &stderrData, bool timedOut)> done);
    QString adbExecutable() const;

    // Tool result builders
    static QJsonObject rpcResult(const QJsonValue &id, const QJsonObject &result);
    static QJsonObject rpcError(const QJsonValue &id, int code, const QString &message);
    static QJsonObject toolText(const QString &text, bool isError = false);
    static QJsonObject toolJson(const QJsonObject &obj, bool isError = false);
    static QJsonObject toolJson(const QJsonArray &arr, bool isError = false);

    // Individual tool handlers
    void toolScreenshot(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolGetLogs(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolClearLogs(const QJsonValue &id, ReplyFn reply);
    void toolGetLogcat(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolGetSettings(const QJsonValue &id, ReplyFn reply);
    void toolUpdateSettings(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolListDevices(const QJsonValue &id, ReplyFn reply);
    void toolConnectDevice(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolDisconnectDevice(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolInstallApk(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolRunAdb(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolDeviceInput(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolRebootDevice(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolListAvds(const QJsonValue &id, ReplyFn reply);
    void toolStartAvd(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolStopAvd(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolGetAvdConfig(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolUpdateAvdConfig(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolCreateAvd(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolListSdkPackages(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolInstallSdkPackages(const QJsonObject &args, const QJsonValue &id, ReplyFn reply);
    void toolGetSystemInfo(const QJsonValue &id, ReplyFn reply);
    void toolGetEnvironment(const QJsonValue &id, ReplyFn reply);

    AppSettings *m_settings;
    LogModel *m_log;
    SdkManager *m_sdk;
    AvdManager *m_avd;
    AdbManager *m_adb;
    EnvManager *m_env;
    SystemInfo *m_sysInfo;

    QTcpServer m_server;
    QHash<QTcpSocket *, QByteArray> m_buffers;
    QString m_lastError;
    int m_requestCount = 0;

    QString m_hostOverride;
    int m_portOverride = 0;
    QString m_apiKeyOverride;
    bool m_hasApiKeyOverride = false;
    bool m_stdioRunning = false;
};
