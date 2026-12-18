#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

class AppSettings;
class LogModel;

// Computes the environment variables needed for Android development and
// writes/removes a managed block in shell profile files.
class EnvManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList variables READ variables NOTIFY variablesChanged)
    Q_PROPERTY(QVariantList shells READ shells CONSTANT)

public:
    explicit EnvManager(AppSettings *settings, LogModel *log, QObject *parent = nullptr);

    QVariantList variables() const;
    QVariantList shells() const;

    Q_INVOKABLE QString scriptForShell(const QString &shell) const;
    Q_INVOKABLE void applyToShell(const QString &shell);
    Q_INVOKABLE void applyAll();
    Q_INVOKABLE QString exportScript() const;
    Q_INVOKABLE QVariantList detectJdks() const;
    Q_INVOKABLE QString detectJavaHome() const;

signals:
    void variablesChanged();

private:
    struct EnvVar {
        QString name;
        QString value;
        QString description;
    };

    QVector<EnvVar> envVars() const;
    QString profilePathFor(const QString &shell) const;
    QString blockFor(const QString &shell) const;
    bool upsertBlock(const QString &path, const QString &block, const QString &commentPrefix);
    QString shellQuote(const QString &value) const;

    AppSettings *m_settings;
    LogModel *m_log;
};
