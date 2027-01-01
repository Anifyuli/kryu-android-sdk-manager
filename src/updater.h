#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QStringDecoder>

class QNetworkReply;

// Update check against GitHub Releases, for release builds only
// (-DKRYU_SELF_UPDATE=ON; source builds leave `supported` false).
// Windows/macOS download and install the new version (`canInstall`);
// Linux packages update through the system's package manager, run with
// pkexec (`canUpgrade`), or the user runs `updateCommand` themselves.
class Updater : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool supported READ supported CONSTANT)
    Q_PROPERTY(bool canInstall READ canInstall CONSTANT)
    Q_PROPERTY(bool canUpgrade READ canUpgrade CONSTANT)
    // The system Kryu runs on, e.g. "Fedora Linux 45 (KDE Plasma Desktop Edition)".
    Q_PROPERTY(QString system READ system CONSTANT)
    // Linux: the command that updates Kryu here, to show ("" when unknown).
    Q_PROPERTY(QString updateCommand READ updateCommand CONSTANT)
    // idle, checking, latest, available, downloading, installing,
    // upgrading, upgraded, error
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY changed)
    Q_PROPERTY(QString releaseUrl READ releaseUrl NOTIFY changed)
    Q_PROPERTY(QString notes READ notes NOTIFY changed) // release notes (Markdown)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QString log READ log NOTIFY changed)     // package manager output
    Q_PROPERTY(int progress READ progress NOTIFY changed)
    // Offer new versions at start (Settings and the update dialog).
    Q_PROPERTY(bool remind READ remind WRITE setRemind NOTIFY changed)
    // A new version is out, not skipped, and reminders are on.
    Q_PROPERTY(bool shouldOffer READ shouldOffer NOTIFY changed)
public:
    explicit Updater(QObject *parent = nullptr);

    bool supported() const;
    bool canInstall() const;
    bool canUpgrade() const;
    QString system() const;
    QString updateCommand() const;
    QString state() const { return m_state; }
    QString latestVersion() const { return m_latest; }
    QString releaseUrl() const { return m_releaseUrl; }
    QString notes() const { return m_notes; }
    QString error() const { return m_error; }
    QString log() const { return m_log; }
    int progress() const { return m_progress; }
    bool remind() const;
    void setRemind(bool on);
    bool shouldOffer() const;

    Q_INVOKABLE void check();
    // Windows/macOS: downloads the installer, then quits and installs it.
    Q_INVOKABLE void install();
    // Linux: updates the package with the package manager (pkexec asks
    // for the password), then checks the installed version.
    Q_INVOKABLE void upgrade();
    // After upgrade(): start the new Kryu once this one has quit.
    Q_INVOKABLE void restart();
    // Don't offer this version again at start.
    Q_INVOKABLE void skip(const QString &version);
    // What changed in a version, from the CHANGELOG.md built into Kryu
    // (Markdown; "" when that version isn't in it).
    Q_INVOKABLE QString changelog(const QString &version) const;

signals:
    void changed();

private:
    void setState(const QString &state, const QString &error = {});
    void launchInstaller(const QString &file);
    void fetchNotes(const QString &tag);
    void checkInstalled();

    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    QProcess m_proc;
    QStringDecoder m_logDecoder{QStringDecoder::System}; // keeps a character split between reads
    QString m_state = QStringLiteral("idle");
    QString m_latest, m_releaseUrl, m_assetUrl, m_assetName, m_notes, m_error, m_log;
    int m_progress = -1;
};
