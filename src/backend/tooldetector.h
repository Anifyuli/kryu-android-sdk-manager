#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>

#include "commandrunner.h"

class AppSettings;
class LogModel;

// Detects development tools on PATH, in dev-env manager shims and inside the
// configured SDK, and installs supporting tools through mise, asdf, SDKMAN
// or the system package manager.
class ToolDetector : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(QVariantList tools READ tools NOTIFY toolsChanged)
    // { id, label, available, bootstrap } — bootstrap: command that installs the manager itself
    Q_PROPERTY(QVariantList installers READ installers NOTIFY toolsChanged)
    // Effective installer id (setting, or first available).
    Q_PROPERTY(QString installer READ installer NOTIFY toolsChanged)
    // Tool name being installed, "" when idle.
    Q_PROPERTY(QString installing READ installing NOTIFY installingChanged)

public:
    ToolDetector(AppSettings *settings, LogModel *log, QObject *parent = nullptr);

    bool scanning() const;
    QVariantList tools() const;
    QVariantList installers() const;
    QString installer() const;
    QString installing() const;

    Q_INVOKABLE void refresh();
    // Command that installs `tool` with the current installer, "" if unsupported.
    Q_INVOKABLE QString installCommand(const QString &tool) const;
    Q_INVOKABLE void install(const QString &tool);
    // Installs the dev-env manager itself (mise / SDKMAN official installers).
    Q_INVOKABLE void bootstrapInstaller(const QString &id);

signals:
    void scanningChanged();
    void toolsChanged();
    void installingChanged();

private:
    QString findExecutable(const QString &name) const;
    QString sdkTool(const QString &relativePath) const;
    QString sdkExecutable(const QString &name) const;
    QStringList systemPackageManagers() const;
    void probe(const QString &group, const QString &name, const QString &path,
               const QString &hint);
    void runInstall(const QString &label, const QString &command);

    AppSettings *m_settings;
    LogModel *m_log;
    CommandRunner m_runner;
    QVariantList m_tools;
    QString m_installing;
    QString m_outputBuffer;
    bool m_scanning = false;
};
