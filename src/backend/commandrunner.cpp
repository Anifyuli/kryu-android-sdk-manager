#include "commandrunner.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>

CommandRunner::CommandRunner(QObject *parent)
    : QObject(parent)
{
    connect(&m_process, &QProcess::readyReadStandardOutput, this, [this] {
        const QString text = m_outDecoder(m_process.readAllStandardOutput());
        m_output += text;
        emit outputReceived(text);
    });
    connect(&m_process, &QProcess::readyReadStandardError, this, [this] {
        const QString text = m_errDecoder(m_process.readAllStandardError());
        m_output += text;
        emit outputReceived(text);
    });
    connect(&m_process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this, [this](int exitCode, QProcess::ExitStatus) { finish(exitCode); });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            emit processError(tr("Failed to start process: %1").arg(m_process.program()));
            finish(-1);
        }
    });
}

bool CommandRunner::busy() const
{
    return m_busy;
}

void CommandRunner::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    emit busyChanged();
}

void CommandRunner::run(const QString &program, const QStringList &arguments,
                        const QString &workingDirectory)
{
    if (m_busy) {
        emit processError(tr("Another command is still running."));
        return;
    }
    m_output.clear();
    m_outDecoder.resetState();
    m_errDecoder.resetState();
    m_process.setWorkingDirectory(workingDirectory.isEmpty() ? QDir::homePath() : workingDirectory);
    m_process.setProgram(program);
    m_process.setArguments(arguments);
    m_process.start();
    setBusy(true);
}

void CommandRunner::runShell(const QString &command, const QString &workingDirectory)
{
    if (m_busy) {
        emit processError(tr("Another command is still running."));
        return;
    }
#ifdef Q_OS_WIN
    run(QStringLiteral("cmd.exe"), {QStringLiteral("/c"), command}, workingDirectory);
#else
    run(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), command}, workingDirectory);
#endif
}

void CommandRunner::sendInput(const QByteArray &data)
{
    if (m_process.state() == QProcess::Running)
        m_process.write(data);
}

void CommandRunner::finish(int exitCode)
{
    setBusy(false);
    emit commandFinished(exitCode, m_output);
}
