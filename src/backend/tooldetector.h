#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>

class AppSettings;
class LogModel;

// Detects development tools on PATH and inside the configured SDK.
class ToolDetector : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(QVariantList tools READ tools NOTIFY toolsChanged)

public:
    ToolDetector(AppSettings *settings, LogModel *log, QObject *parent = nullptr);

    bool scanning() const;
    QVariantList tools() const;

    Q_INVOKABLE void refresh();

signals:
    void scanningChanged();
    void toolsChanged();

private:
    QString findExecutable(const QString &name) const;
    QString sdkTool(const QString &relativePath) const;
    QString sdkExecutable(const QString &name) const;
    void probe(const QString &name, const QString &path);

    AppSettings *m_settings;
    LogModel *m_log;
    QVariantList m_tools;
    bool m_scanning = false;
};
