#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringDecoder>
#include <QStringList>

// Runs an external process asynchronously and streams its combined
// stdout/stderr output. Only one command may run at a time.
class CommandRunner : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit CommandRunner(QObject *parent = nullptr);

    bool busy() const;

    // Runs `program` with `arguments` in `workingDirectory`.
    Q_INVOKABLE void run(const QString &program, const QStringList &arguments = {},
                         const QString &workingDirectory = {});

    // Runs a command through the system shell (handy for pipes/quoting).
    Q_INVOKABLE void runShell(const QString &command, const QString &workingDirectory = {});

    // Writes raw bytes to the running process' stdin.
    Q_INVOKABLE void sendInput(const QByteArray &data);

signals:
    void busyChanged();
    void outputReceived(const QString &text);
    void processError(const QString &message);
    void commandFinished(int exitCode, const QString &output);

private:
    void setBusy(bool busy);
    void finish(int exitCode);

    QProcess m_process;
    QString m_output;
    // One decoder per stream keeps a character that a read cut in two.
    QStringDecoder m_outDecoder{QStringDecoder::System};
    QStringDecoder m_errDecoder{QStringDecoder::System};
    bool m_busy = false;
};
