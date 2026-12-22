#pragma once

#include <QObject>
#include <QVariantMap>

class AppSettings;

// Snapshot of the development machine: OS, CPU, memory, GPU, disk space on
// the SDK volume and emulator acceleration (KVM / hypervisor) status.
class SystemInfo : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap info READ info NOTIFY changed)

public:
    explicit SystemInfo(AppSettings *settings, QObject *parent = nullptr);

    QVariantMap info() const;
    Q_INVOKABLE void refresh();

signals:
    void changed();

private:
    AppSettings *m_settings;
    QVariantMap m_info;
};
