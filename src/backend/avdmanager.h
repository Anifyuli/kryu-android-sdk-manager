#pragma once

#include <QHash>
#include <QObject>
#include <QVariantMap>
#include <QString>
#include <QTimer>
#include <QStringList>
#include <QUrl>
#include <QVariantList>

class AppSettings;
class CommandRunner;
class LogModel;
class SdkManager;

// Wraps `avdmanager` and the `emulator` binary: AVD listing, creation,
// deletion and launching.
class AvdManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QVariantList avds READ avds NOTIFY avdsChanged)
    Q_PROPERTY(QVariantList systemImages READ systemImages NOTIFY systemImagesChanged)
    // Device profiles, enriched from sdklib's device XML: { id, name, oem,
    // category (phone|tablet|wear|desktop|tv|car|xr), play, minApi, width,
    // height, density, diagonal, ram, skin, obsolete }
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    // Installed + downloadable system images: { path, api, apiNum, tag,
    // services, abi, description, installed }
    Q_PROPERTY(QVariantList imageCatalog READ imageCatalog NOTIFY systemImagesChanged)
    // Name of an AVD waiting for its system image download, "" if none.
    Q_PROPERTY(QString pendingCreate READ pendingCreate NOTIFY pendingCreateChanged)
    // AVDs launched by Kryu that have not finished booting yet.
    Q_PROPERTY(QStringList starting READ starting NOTIFY startingChanged)
    // Device frames (emulator skins): { name, label, path, source }
    Q_PROPERTY(QVariantList skins READ skins NOTIFY skinsChanged)

public:
    AvdManager(AppSettings *settings, SdkManager *sdk, CommandRunner *runner,
               LogModel *log, QObject *parent = nullptr);

    bool busy() const;
    QVariantList avds() const;
    QVariantList systemImages() const;
    QVariantList devices() const;
    QVariantList skins() const;
    QVariantList imageCatalog() const;
    QString pendingCreate() const { return m_pendingCreate.value(QStringLiteral("name")).toString(); }
    QStringList starting() const { return m_starting; }

    Q_INVOKABLE QString avdHome() const;
    Q_INVOKABLE QString avdPathFor(const QString &name) const;
    Q_INVOKABLE QString avdmanagerPath() const;
    // deviceList: also re-read the device definitions (`avdmanager list
    // device`, a Java start). They hardly change: a page opening skips it.
    Q_INVOKABLE void refresh(bool deviceList = true);
    // `skinPath` empty = no device frame.
    Q_INVOKABLE void createAvd(const QString &name, const QString &systemImage,
                               const QString &deviceId, const QString &skinPath = QString());
    // Android Studio-style creation. spec: { name (display name), image,
    // device, config (avdConfig keys) }. Downloads the image first if needed.
    Q_INVOKABLE void createVirtualDevice(const QVariantMap &spec);
    // Copies a skin folder (or extracts a .zip) into Kryu's skins dir.
    Q_INVOKABLE bool importSkin(const QUrl &source);
    Q_INVOKABLE QString userSkinsDir() const;
    Q_INVOKABLE void deleteAvd(const QString &name);
    // headless: no emulator window (-no-window); view it on the Devices page.
    // coldBoot: this once, skip the Quick Boot snapshot (-no-snapshot-load).
    Q_INVOKABLE bool launchAvd(const QString &name, bool headless = false, bool coldBoot = false);
    // Read/write the editable hardware fields of an AVD's config.ini,
    // similar to the "Edit" dialog in Android Studio.
    Q_INVOKABLE QVariantMap avdConfig(const QString &name) const;
    // Besides avdConfig keys, props may hold: boot (quick|cold|snapshot) +
    // snapshot, device (profile id: screen and maker follow it), image
    // (system image path: the AVD's data is erased; downloaded first when
    // missing) and sdcard ("" none, "<n>M|G" new card, or an image file).
    Q_INVOKABLE bool updateAvdConfig(const QString &name, const QVariantMap &props);
    // Saved emulator snapshots of an AVD, for "boot from snapshot".
    Q_INVOKABLE QStringList avdSnapshots(const QString &name) const;
    // Re-reads the AVD folders only (refresh() also runs avdmanager).
    void scanAvds();

signals:
    void busyChanged();
    void avdsChanged();
    void systemImagesChanged();
    void devicesChanged();
    void skinsChanged();
    void pendingCreateChanged();
    void startingChanged();
    // Creating an AVD failed; why, in words (shown in a dialog: the wizard
    // has closed by then). javaProblem: Java is the cause (Settings fixes it).
    void createFailed(const QString &name, const QString &why, bool javaProblem);

private:
    void scanSkins();
    void rebuildSystemImages();
    void parseDevices(const QString &output);
    void onRunnerFinished(int exitCode, const QString &output);
    void startDevicesList();
    void loadDeviceCatalog();
    void runDeferred();
    QString shellQuote(const QString &value) const;

    AppSettings *m_settings;
    SdkManager *m_sdk;
    CommandRunner *m_runner;
    LogModel *m_log;

    QVariantList m_avds;
    QVariantList m_systemImages;
    QVariantList m_devices;
    QVariantList m_skins;
    QVariantList m_imageCatalog;
    QHash<QString, QVariantMap> m_deviceCatalog; // by device id
    QString m_deviceCatalogJar;
    QVariantMap m_createConfig; // applied to config.ini once avdmanager finishes
    QVariantMap m_pendingCreate; // waiting for a system image download
    QVariantMap m_pendingEdit;
    // Emulator output: each launch writes to a file, followed into the log.
    QHash<QString, qint64> m_emulatorLogs; // file -> bytes already read
    QStringList m_starting;
    QHash<QString, qint64> m_startPids; // AVD -> its emulator process, while starting
    void setStarting(const QString &name, bool on);
    QTimer m_emulatorTail;
    void readEmulatorLogs();   // { name, props }: an image change waiting for its download
    QString m_createSdcard;      // avdmanager -c: "" none, "512M" new, or image path
    QString m_pendingAction;
    // When our runner is busy (e.g. creating an AVD) we defer requests
    // instead of dropping them on the floor.
    bool m_devicesRetry = false;
    bool m_deferredValid = false;
    bool m_deferredShell = false;
    QString m_deferredProgram;
    QStringList m_deferredArgs;
    QString m_deferredWorkDir;
    QString m_deferredDoneAction;
};
