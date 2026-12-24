#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

class AppSettings;
class LogModel;

// Computes the environment variables needed for Android development,
// compares them with the live environment and shell profiles, and
// writes/removes a managed block in shell profile files.
class EnvManager : public QObject
{
    Q_OBJECT
    // { name, value, current, status: ok|differs|unset, description }
    Q_PROPERTY(QVariantList variables READ variables NOTIFY changed)
    // { dir, inPath }
    Q_PROPERTY(QVariantList pathEntries READ pathEntries NOTIFY changed)
    // { id, label, profile, installed, configured, current }
    Q_PROPERTY(QVariantList shells READ shells NOTIFY changed)
    // Definitions of ANDROID_* / JAVA_HOME outside Kryu's block: { file, line, text }
    Q_PROPERTY(QVariantList externalDefinitions READ externalDefinitions NOTIFY changed)

public:
    explicit EnvManager(AppSettings *settings, LogModel *log, QObject *parent = nullptr);

    QVariantList variables() const;
    QVariantList pathEntries() const;
    QVariantList shells() const;
    QVariantList externalDefinitions() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE QString scriptForShell(const QString &shell) const;
    Q_INVOKABLE void applyToShell(const QString &shell);
    Q_INVOKABLE void applyAll();
    Q_INVOKABLE QString exportScript() const;
    Q_INVOKABLE QVariantList detectJdks() const { return findJdks(); }
    // JDKs in the usual places (Android Studio's JBR, /usr/lib/jvm, mise, sdkman, ...).
    static QVariantList findJdks();
    Q_INVOKABLE QString detectJavaHome() const;

signals:
    void changed();

private:
    struct EnvVar {
        QString name;
        QString value;
        QString description;
    };

    QVector<EnvVar> envVars() const;
    QStringList sdkPathDirs() const;
    // Completion script for `kryu` shipped next to the app (Windows zip/msi,
    // macOS bundle); empty when the system has it (Linux packages).
    QString bundledCompletion(const QString &shell) const;
    QString ndkHome() const;
    QString profilePathFor(const QString &shell) const;
    QString blockFor(const QString &shell) const;
    bool upsertBlock(const QString &path, const QString &block);
    QString shellQuote(const QString &value) const;

    AppSettings *m_settings;
    LogModel *m_log;
};
