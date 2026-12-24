#pragma once

#include <QNetworkAccessManager>
#include <QNetworkReply> // complete type: busy() reads the QPointer inline (Qt 6.8 needs it)
#include <QObject>
#include <QPointer>
#include <QProcess>

class AppSettings;
class LogModel;
class QFile;

// Kryu's own Java for the SDK tools, like Android Studio's: the JetBrains
// Runtime (JBR), downloaded from JetBrains into Kryu's data folder. Used
// when Settings › Java for SDK tools is "Kryu (JBR)".
class JavaRuntime : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool installed READ installed NOTIFY changed)
    Q_PROPERTY(QString version READ version NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(int progress READ progress NOTIFY changed) // 0-100, -1 when unknown
public:
    JavaRuntime(AppSettings *settings, LogModel *log, QObject *parent = nullptr);

    // The JBR's home (JAVA_HOME), "" when not installed.
    static QString home();
    bool installed() const { return !home().isEmpty(); }
    QString version() const;
    bool busy() const { return m_reply || m_proc.state() != QProcess::NotRunning; }
    int progress() const { return m_progress; }

    // Downloads the latest JBR release and puts it in place of the old one.
    Q_INVOKABLE void install();

    // Why a Java SDK tool (sdkmanager, avdmanager) failed, from its output,
    // when Java is the cause (none, or older than 17); "" otherwise.
    static QString problem(const QString &toolOutput, const QString &tool);

signals:
    void changed();

private:
    void fail(const QString &why);
    void download(const QString &tag);
    void extract();

    AppSettings *m_settings;
    LogModel *m_log;
    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    QProcess m_proc;
    QFile *m_file = nullptr;
    QString m_tmpDir;
    int m_progress = -1;
};
