#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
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
    // Why the last package list failed (e.g. no Java), "" when it worked.
    Q_PROPERTY(QString listError READ listError NOTIFY statusChanged)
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
    // What the SDK is doing now, for the progress panel: a title ("Installing
    // platforms/android-36"), the latest sdkmanager line, its percentage (-1
    // when unknown) and how many actions wait behind it. Empty title = idle.
    Q_PROPERTY(QString taskTitle READ taskTitle NOTIFY taskChanged)
    Q_PROPERTY(QString taskDetail READ taskDetail NOTIFY taskChanged)
    Q_PROPERTY(int taskProgress READ taskProgress NOTIFY taskChanged)
    Q_PROPERTY(int queuedTasks READ queuedTasks NOTIFY taskChanged)
    Q_PROPERTY(QVariantList installed READ installed NOTIFY packagesChanged)
    Q_PROPERTY(QVariantList available READ available NOTIFY packagesChanged)
    Q_PROPERTY(QVariantList updates READ updates NOTIFY packagesChanged)
    // Package sizes in bytes, keyed by path with ";" separators: download
    // size from Google's repository XML, disk size of installed packages.
    Q_PROPERTY(QVariantMap downloadSizes READ downloadSizes NOTIFY sizesChanged)
    Q_PROPERTY(QVariantMap diskSizes READ diskSizes NOTIFY sizesChanged)

public:
    SdkManager(AppSettings *settings, CommandRunner *runner, LogModel *log,
               QObject *parent = nullptr);

    QString sdkPath() const;
    QString listError() const { return m_listError; }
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
    // Starts filling downloadSizes/diskSizes (once; disk sizes follow later
    // package changes). Only the SDK Packages page asks, so nothing else pays.
    Q_INVOKABLE void loadSizes();
    // SDK cleaner: installed packages that can likely go. `usedImages` are the
    // AVDs' image.sysdir.1 values. Each: {path, kind: "image"|"older", newer}.
    Q_INVOKABLE QVariantList cleanupCandidates(const QStringList &usedImages) const;
    // The rule behind it: system images no AVD uses; of build-tools, ndk and
    // cmake, every version older than the newest stable one (newer previews stay).
    static QVariantList cleanupCandidatesFor(const QStringList &installed, const QStringList &usedImages);

signals:
    void sdkPathChanged();
    void busyChanged();
    void statusChanged();
    void packagesChanged();
    void downloadProgressChanged();
    void taskChanged();
    // An install, removal, update or the command-line tools ended (not a list refresh).
    void taskFinished(const QString &title, bool ok);
    void sitesChanged();
    void sizesChanged();

private:
    QString m_listError;
    void runSdkmanager(const QStringList &arguments, bool autoAcceptLicenses = false);
    void downloadCmdlineTools(const QUrl &url);
    void parsePackageList(const QString &output);
    void applyParsedPackages();
    void onRunnerFinished(int exitCode, const QString &output);
    void onRunnerOutput(const QString &text);
    void onDownloadProgress(qint64 received, qint64 total);
    void onDownloadFinished();
    QString shellQuote(const QString &value) const;
    QString missingLoaderHint() const;
    void enqueueAction(const QString &doneAction, const QStringList &args, bool needsLicenses);
    void beginAction(const QString &doneAction, const QStringList &args, bool needsLicenses);
    void startNextAction();
    void setTask(const QString &title, const QString &detail = {}, int progress = -1);
    QString titleFor(const QString &action, const QStringList &args) const;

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

    QString m_taskTitle;
    QString m_taskDetail;
    int m_taskProgress = -1;

public:
    QString taskTitle() const { return m_taskTitle; }
    QString taskDetail() const { return m_taskDetail; }
    int taskProgress() const { return m_taskProgress; }
    int queuedTasks() const { return int(m_actionQueue.size()); }
    QVariantMap downloadSizes() const { return m_downloadSizes; }
    QVariantMap diskSizes() const { return m_diskSizes; }

private:
    void fetchDownloadSizes();
    void measureInstalled();
    QVariantMap m_downloadSizes;
    QVariantMap m_diskSizes;
    bool m_sizesFetched = false;
};
