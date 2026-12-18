#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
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
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)

public:
    AvdManager(AppSettings *settings, SdkManager *sdk, CommandRunner *runner,
               LogModel *log, QObject *parent = nullptr);

    bool busy() const;
    QVariantList avds() const;
    QVariantList systemImages() const;
    QVariantList devices() const;

    Q_INVOKABLE QString avdHome() const;
    Q_INVOKABLE QString avdmanagerPath() const;
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void createAvd(const QString &name, const QString &systemImage,
                               const QString &deviceId);
    Q_INVOKABLE void deleteAvd(const QString &name);
    Q_INVOKABLE void launchAvd(const QString &name);

signals:
    void busyChanged();
    void avdsChanged();
    void systemImagesChanged();
    void devicesChanged();

private:
    void scanAvds();
    void parseDevices(const QString &output);
    void onRunnerFinished(int exitCode, const QString &output);
    QString shellQuote(const QString &value) const;

    AppSettings *m_settings;
    SdkManager *m_sdk;
    CommandRunner *m_runner;
    LogModel *m_log;

    QVariantList m_avds;
    QVariantList m_systemImages;
    QVariantList m_devices;
    QString m_pendingAction;
};
