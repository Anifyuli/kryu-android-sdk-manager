#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>

class QNetworkReply;

// Update check against GitHub Releases, for release builds only
// (-DKRYU_SELF_UPDATE=ON; source builds leave `supported` false).
// Windows/macOS download and install the new version (`canInstall`);
// Linux only tells: the package manager does the update.
class Updater : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool supported READ supported CONSTANT)
    Q_PROPERTY(bool canInstall READ canInstall CONSTANT)
    // idle, checking, latest, available, downloading, installing, error
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY changed)
    Q_PROPERTY(QString releaseUrl READ releaseUrl NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(int progress READ progress NOTIFY changed)
public:
    explicit Updater(QObject *parent = nullptr);

    bool supported() const;
    bool canInstall() const;
    QString state() const { return m_state; }
    QString latestVersion() const { return m_latest; }
    QString releaseUrl() const { return m_releaseUrl; }
    QString error() const { return m_error; }
    int progress() const { return m_progress; }

    Q_INVOKABLE void check();
    // Downloads the installer for this build, then quits and installs it.
    Q_INVOKABLE void install();

signals:
    void changed();

private:
    void setState(const QString &state, const QString &error = {});
    void launchInstaller(const QString &file);

    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    QString m_state = QStringLiteral("idle");
    QString m_latest, m_releaseUrl, m_assetUrl, m_assetName, m_error;
    int m_progress = -1;
};
