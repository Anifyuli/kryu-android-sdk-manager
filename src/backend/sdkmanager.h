#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVector>

class AppSettings;
class CommandRunner;
class LogModel;

struct SdkPackage {
    QString path;
    QString version;
    QString description;
    QString location;
};

// Wraps the Android `sdkmanager` CLI: listing, installing, uninstalling,
// updating packages and downloading the command-line tools themselves.
class SdkManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString sdkPath READ sdkPath NOTIFY sdkPathChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool cmdlineToolsInstalled READ cmdlineToolsInstalled NOTIFY statusChanged)
    Q_PROPERTY(bool licensesAccepted READ licensesAccepted NOTIFY statusChanged)
    // true when cmdline-tools is the new "Android CLI" wrapper, which ignores
    // custom update sites (repositories.cfg).
    Q_PROPERTY(bool usesAndroidCli READ usesAndroidCli NOTIFY statusChanged)
    // Google's built-in repositories: { name, url } (read-only)
    Q_PROPERTY(QVariantList defaultSites READ defaultSites CONSTANT)
    // User update sites from repositories.cfg: { name, url, enabled }
    Q_PROPERTY(QVariantList userSites READ userSites NOTIFY sitesChanged)
    Q_PROPERTY(int downloadProgress READ downloadProgress NOTIFY downloadProgressChanged)
    Q_PROPERTY(QVariantList installed READ installed NOTIFY packagesChanged)
    Q_PROPERTY(QVariantList available READ available NOTIFY packagesChanged)
    Q_PROPERTY(QVariantList updates READ updates NOTIFY packagesChanged)

public:
    SdkManager(AppSettings *settings, CommandRunner *runner, LogModel *log,
               QObject *parent = nullptr);

    QString sdkPath() const;
    bool busy() const;
    bool cmdlineToolsInstalled() const;
    bool licensesAccepted() const;
    bool usesAndroidCli() const;
    QVariantList defaultSites() const;
    QVariantList userSites() const;
    // Replaces all user sites; returns false (and logs) on invalid input.
    Q_INVOKABLE bool setUserSites(const QVariantList &sites);
    Q_INVOKABLE QString repositoriesCfgPath() const;
    int downloadProgress() const;
    QVariantList installed() const;
    QVariantList available() const;
    QVariantList updates() const;

    Q_INVOKABLE QString sdkmanagerPath() const;
    Q_INVOKABLE QString platformToolsPath() const;
    Q_INVOKABLE QString emulatorPath() const;
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void install(const QString &path);
    Q_INVOKABLE void uninstall(const QString &path);
    Q_INVOKABLE void installMany(const QStringList &paths);
    Q_INVOKABLE void uninstallMany(const QStringList &paths);
    Q_INVOKABLE void update();
    Q_INVOKABLE void acceptLicenses();
    Q_INVOKABLE void installCmdlineTools();

signals:
    void sdkPathChanged();
    void busyChanged();
    void statusChanged();
    void packagesChanged();
    void downloadProgressChanged();
    void sitesChanged();

private:
    void runSdkmanager(const QStringList &arguments, bool autoAcceptLicenses = false);
    void parsePackageList(const QString &output);
    void applyParsedPackages();
    void onRunnerFinished(int exitCode, const QString &output);
    void onRunnerOutput(const QString &text);
    void onDownloadProgress(qint64 received, qint64 total);
    void onDownloadFinished();
    QString shellQuote(const QString &value) const;
    void enqueueAction(const QString &doneAction, const QStringList &args, bool needsLicenses);
    void beginAction(const QString &doneAction, const QStringList &args, bool needsLicenses);
    void startNextAction();

    AppSettings *m_settings;
    CommandRunner *m_runner;
    LogModel *m_log;
    QNetworkAccessManager *m_network;
    QTimer m_refreshTimer; // debounces refresh after SDK path / source edits

    QVector<SdkPackage> m_parsedInstalled;
    QVector<SdkPackage> m_parsedAvailable;
    QVector<SdkPackage> m_parsedUpdates;

    QString m_pendingOutput;
    bool m_autoAcceptLicenses = false;
    QString m_pendingAction;
    QString m_doneAction;
    QStringList m_nextArgs;
    QVariantList m_actionQueue;

    QPointer<QNetworkReply> m_downloadReply;
    QString m_downloadFilePath;
    int m_downloadProgress = -1;
    bool m_extractingTools = false;
};
