#pragma once

#include <QHash>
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
    Q_PROPERTY(int queuedInstalls READ queuedInstalls NOTIFY installingChanged) // waiting their turn
    // mise's global config file, and how many tools it lists that aren't
    // installed yet (tools() entries carry "declared" / "declaredMissing").
    Q_PROPERTY(QString miseConfigFile READ miseConfigFile CONSTANT)
    Q_PROPERTY(int miseMissing READ miseMissing NOTIFY toolsChanged)

public:
    ToolDetector(AppSettings *settings, LogModel *log, QObject *parent = nullptr);

    bool scanning() const;
    QVariantList tools() const;
    QVariantList installers() const;
    QString installer() const;
    QString installing() const;
    int queuedInstalls() const { return int(m_installQueue.size()); }

    Q_INVOKABLE void refresh();
    // Command that installs `tool` with the current installer, "" if unsupported.
    Q_INVOKABLE QString installCommand(const QString &tool) const;
    Q_INVOKABLE void install(const QString &tool);
    // Installs the dev-env manager itself (mise / SDKMAN official installers).
    Q_INVOKABLE void bootstrapInstaller(const QString &id);
    // `mise install`: installs everything the mise config lists.
    Q_INVOKABLE void installDeclared();
    QString miseConfigFile() const;
    int miseMissing() const { return m_miseMissing; }

signals:
    void scanningChanged();
    void toolsChanged();
    void installingChanged();
    void installFinished(const QString &tool, bool ok);

private:
    QString installCommandWith(const QString &tool, const QString &id) const;
    QString findExecutable(const QString &name) const;
    QString sdkTool(const QString &relativePath) const;
    QString sdkExecutable(const QString &name) const;
    QStringList systemPackageManagers() const;
    void probe(const QString &group, const QString &name, const QString &path,
               const QString &hint);
    void runInstall(const QString &label, const QString &command);
    void scanMiseConfig();
    int m_miseMissing = 0;

    AppSettings *m_settings;
    LogModel *m_log;
    CommandRunner m_runner;
    QVariantList m_tools;
    QString m_installing;
    QList<QPair<QString, QString>> m_installQueue; // label, command
    QString m_outputBuffer;
    bool m_scanning = false;
};
