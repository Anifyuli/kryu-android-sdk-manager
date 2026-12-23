#pragma once

#include <QObject>
#include <QPointer>
#include <QProcess>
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
    // Hands freed heap memory back to the system (glibc keeps it otherwise).
    Q_INVOKABLE void releaseMemory();
    // The GPU the window renders on (dGPU when launched on it), from the
    // scene graph: info()["renderGpu"].
    void setRenderGpu(const QString &name);

signals:
    void changed();

private:
    AppSettings *m_settings;
    QVariantMap m_info;
    QString m_renderGpu;
    QPointer<QProcess> m_accelCheck;
    void checkAcceleration();
};
