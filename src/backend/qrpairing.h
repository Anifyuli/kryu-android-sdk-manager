#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QTimer>

#include <functional>

class AdbManager;
class LogModel;
class QProcess;

// Wi-Fi pairing by QR code, as Android Studio does it: Kryu shows a QR code
// with a random service name and password; the phone (Wireless debugging ›
// Pair device with QR code) scans it and announces that name over mDNS.
// Kryu finds it with `adb mdns services`, runs `adb pair`, then connects to
// the phone's connect service from the same address.
class QrPairing : public QObject
{
    Q_OBJECT
    // "" (idle), waiting (for the scan), pairing, connecting, done, failed
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString qrImage READ qrImage NOTIFY changed) // SVG data URL
    // Modules across, quiet zone included: the view scales by a whole number so every module is sharp.
    Q_PROPERTY(int qrModules READ qrModules NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)

public:
    QrPairing(AdbManager *adb, LogModel *log, QObject *parent = nullptr);

    QString state() const { return m_state; }
    QString qrImage() const { return m_qrImage; }
    QString message() const { return m_message; }
    int qrModules() const { return m_qrModules; }

    Q_INVOKABLE void start();
    Q_INVOKABLE void cancel();

    // The QR code for `text` as an SVG data URL (dark modules on white).
    static QString qrDataUrl(const QString &text, int *modules = nullptr);
    // From `adb mdns services` output: the address (host:port) of the
    // service named `name` (empty name: any) of `type`, on `host` if given.
    static QString findService(const QString &output, const QString &name, const QString &type,
                               const QString &host = {});

signals:
    void changed();

private:
    void poll();
    void setState(const QString &state, const QString &message = {});
    void adb(const QStringList &args, const std::function<void(int, const QString &)> &done);

    AdbManager *m_adb;
    LogModel *m_log;
    QTimer m_timer;
    QElapsedTimer m_since;
    QPointer<QProcess> m_proc;
    QString m_state, m_qrImage, m_message;
    QString m_name, m_password, m_host;
    int m_qrModules = 0;
};
