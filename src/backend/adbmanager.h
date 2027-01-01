#pragma once

#include <QHash>
#include <QSet>
#include <QStringDecoder>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QThread>
#include <QQuickImageProvider>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class AppSettings;
class LogModel;
class QProcess;
class QTcpSocket;
class StreamDecoder;
class EmulatorGrpc;

// Latest screen capture per device serial, served to QML as
// image://adbscreen/<serial>?<frame-number>.
class AdbScreenProvider : public QQuickImageProvider
{
public:
    AdbScreenProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
    void store(const QString &serial, const QImage &image);

private:
    QMutex m_mutex;
    QHash<QString, QImage> m_images;
};

// Physical/virtual devices seen by adb: detection, wireless pairing,
// commands, saved devices and a framed live screen view.
class AdbManager : public QObject
{
    Q_OBJECT
    // { serial, state, model, manufacturer, android, sdk, abi, width,
    //   height, density, battery, wireless, emulator, saved, name }
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    // Emulator serials asked to stop that adb still lists.
    Q_PROPERTY(QStringList stopping READ stopping NOTIFY stoppingChanged)
    // Saved devices: { address, name, model }
    Q_PROPERTY(QVariantList saved READ saved NOTIFY savedChanged)
    // Polls `adb devices` while true (set by the Devices page).
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool adbAvailable READ adbAvailable NOTIFY devicesChanged)
    Q_PROPERTY(bool scrcpyAvailable READ scrcpyAvailable CONSTANT)
    // Serial being mirrored, "" when none.
    Q_PROPERTY(QString mirroring READ mirroring NOTIFY mirroringChanged)
    Q_PROPERTY(bool commandRunning READ commandRunning NOTIFY commandRunningChanged)
    // How the screen is mirrored: "stream" (scrcpy-server H.264, smooth) or
    // "screencap" (PNG polling fallback); "" when not mirroring.
    Q_PROPERTY(QString mirrorMode READ mirrorMode NOTIFY mirroringChanged)
    // The stream comes from the emulator's own gRPC endpoint, not scrcpy.
    Q_PROPERTY(bool emulatorStream READ emulatorStream NOTIFY mirroringChanged)
    // The device's own screen is off while mirroring continues (stream only).
    Q_PROPERTY(bool screenOff READ screenOff NOTIFY screenOffChanged)
    // Stream statistics, refreshed every second while streaming:
    // frames shown per second and ms from a frame's bytes arriving to it
    // being on screen (-1 when unknown). KRYU_STREAM_STATS=1 also prints
    // them to stdout (see scripts/stream-latency.py).
    Q_PROPERTY(int streamFps READ streamFps NOTIFY statsChanged)
    Q_PROPERTY(double streamLatency READ streamLatency NOTIFY statsChanged)

public:
    AdbManager(AppSettings *settings, LogModel *log, AdbScreenProvider *screens,
               QObject *parent = nullptr);
    ~AdbManager() override;

    QVariantList devices() const { return m_devices; }
    QVariantList saved() const;
    bool active() const { return m_active; }
    void setActive(bool active);
    bool adbAvailable() const;
    bool scrcpyAvailable() const;
    QString mirroring() const { return m_mirrorSerial; }
    bool commandRunning() const { return m_console != nullptr; }
    QString mirrorMode() const { return m_mirrorSerial.isEmpty() ? QString() : m_mirrorMode; }
    bool emulatorStream() const { return m_emu != nullptr; }
    int streamFps() const { return m_statFps; }
    double streamLatency() const { return m_statLatency; }

    Q_INVOKABLE QString adbPath() const;
    Q_INVOKABLE void refresh();
    // Wireless debugging. address = host:port.
    Q_INVOKABLE void pair(const QString &address, const QString &code);
    Q_INVOKABLE void connectDevice(const QString &address);
    Q_INVOKABLE void disconnectDevice(const QString &serial);
    // Saved devices (persisted in settings).
    Q_INVOKABLE void saveDevice(const QString &address, const QString &name, const QString &model);
    Q_INVOKABLE void forgetDevice(const QString &address);
    // Your own name for a phone, kept by its hardware serial (ro.serialno),
    // so it follows the phone over USB and every wireless address. "" resets.
    Q_INVOKABLE void renameDevice(const QString &serial, const QString &name);
    // Frame (skin path) remembered per device, "" = none.
    Q_INVOKABLE QString frameFor(const QString &serial) const;
    Q_INVOKABLE void setFrameFor(const QString &serial, const QString &skinPath);
    // Keep the device from sleeping: "stay awake while powered" plus the
    // longest screen timeout. The original values are saved and restored
    // when turned off. Persists on the device after Kryu exits.
    Q_INVOKABLE bool isKeptAwake(const QString &serial) const;
    Q_INVOKABLE void setKeepAwake(const QString &serial, bool on);
    // Parsed emulator skin layout: { background, mask, width, height,
    // displayX, displayY, displayWidth, displayHeight } or {} if unusable.
    Q_INVOKABLE QVariantMap skinLayout(const QString &skinPath) const;

    // Console: arguments as typed after "adb", run for `serial` (may be "").
    Q_INVOKABLE void runCommand(const QString &serial, const QString &commandLine);
    Q_INVOKABLE void cancelCommand();
    // Shut a running emulator down (adb emu kill).
    Q_INVOKABLE void stopEmulator(const QString &serial);
    QStringList stopping() const { return m_stopping; }
    Q_INVOKABLE void reboot(const QString &serial, const QString &mode);
    Q_INVOKABLE void installApk(const QString &serial, const QString &apkPath);
    // Files dropped on a device's screen, one after another: an APK installs,
    // anything else (folders too) is copied to the device's Download folder.
    Q_INVOKABLE void dropFiles(const QString &serial, const QStringList &paths);
    Q_INVOKABLE void screenshot(const QString &serial);
    // Rotate the screen a quarter turn: +1 left (counter-clockwise), -1 right.
    // Locks rotation, like the emulator's rotate buttons.
    Q_INVOKABLE void rotate(const QString &serial, int direction);
    // Emulator extended controls, through its console (adb emu). Only the
    // console commands those controls use are let through.
    // emulatorCommands: each a list of words, run in order; ends in emulatorControlResult.
    Q_INVOKABLE void emulatorCommands(const QString &serial, const QVariantList &commands, const QString &doneText);
    // emulatorQuery: one read-only command (power display, gsm status, sensor get x,
    // sensor status, avd snapshot list); its output comes in emulatorQueryResult.
    Q_INVOKABLE void emulatorQuery(const QString &serial, const QStringList &command);
    // A GPX or KML route, one "geo fix" per point: at the file's own pace
    // (GPX times) or one point a second, faster by `speed`.
    Q_INVOKABLE QString playRoute(const QString &serial, const QString &path, double speed); // error, or ""
    Q_INVOKABLE void stopRoute();
    // Whether the extended controls may send this console command (also no line breaks).
    static bool emuCommandAllowed(const QStringList &command, QString *why = nullptr);
    // Play the device's sound on this computer (scrcpy, Android 11+).
    Q_INVOKABLE bool isAudioOn(const QString &serial) const { return m_audio.contains(serial); }
    Q_INVOKABLE void setAudio(const QString &serial, bool on);
    // Turn the device's display off/on while the stream keeps running.
    Q_INVOKABLE void setScreenOff(bool off);
    bool screenOff() const { return m_screenOff; }
    // Keyboard to the mirrored device (stream only). Returns false for keys
    // the device doesn't take, so the window can still use them.
    Q_INVOKABLE bool keyboard(int qtKey, int modifiers, const QString &text, bool down);
    Q_INVOKABLE void keyEvent(const QString &serial, const QString &key);
    // Press and release like a physical button, so holding works (power
    // menu on a long Power press, etc.). heldMs is used without a stream.
    Q_INVOKABLE void keyDown(const QString &serial, const QString &key);
    Q_INVOKABLE void keyUp(const QString &serial, const QString &key, int heldMs);
    Q_INVOKABLE void tap(const QString &serial, int x, int y);
    Q_INVOKABLE void swipe(const QString &serial, int x1, int y1, int x2, int y2, int ms);
    Q_INVOKABLE void startMirror(const QString &serial);
    // Another manager that mirrors one device on its own (a pop-out window):
    // its own stream, decoder, input and stats, no device polling. Frames
    // go to the same image provider, keyed by serial. Give it back with
    // releaseMirror() when its window closes.
    Q_INVOKABLE QObject *createMirror();
    Q_INVOKABLE void releaseMirror(QObject *mirror);
    Q_INVOKABLE void stopMirror();
    Q_INVOKABLE void launchScrcpy(const QString &serial);
    // Input for the streamed screen, in video pixels (w×h = video size).
    // action: 0 down, 1 up, 2 move.
    Q_INVOKABLE void touch(int action, int x, int y, int w, int h);
    // Restrict where a (transparent, frameless) window takes input; rects are
    // Qt.rect() or {x, y, width, height} in window coordinates. Clicks elsewhere pass
    // through to what is behind it.
    Q_INVOKABLE void setInputMask(QObject *window, const QVariantList &rects);
    // Window icon from a resource/file path (e.g. ":/icons/device-window.svg").
    Q_INVOKABLE void setWindowIcon(QObject *window, const QString &path);
    // Give a window its own app identity (Wayland app-id), so the taskbar
    // shows it apart from Kryu, like the emulator next to Android Studio.
    Q_INVOKABLE void setWindowAppId(QObject *window, const QString &appId);
    // A view showing the stream calls this when a new frame reached the
    // screen (QQuickWindow::frameSwapped).
    Q_INVOKABLE void frameShown();
    Q_INVOKABLE void scroll(int x, int y, int w, int h, qreal vertical, qreal horizontal);

signals:
    void devicesChanged();
    void stoppingChanged();
    void savedChanged();
    void activeChanged();
    void mirroringChanged();
    void commandRunningChanged();
    void statsChanged();
    void keepAwakeChanged(const QString &serial);
    void audioChanged(const QString &serial);
    void screenOffChanged();
    void screenshotSaved(const QString &serial, const QString &file);
    // Progress of dropFiles(): busy while it works, then ok or not.
    void dropStatus(const QString &serial, const QString &text, bool busy, bool ok);
    void rotationChanged(const QString &serial, int rotation); // 0-3, quarter turns CCW
    void emulatorControlResult(const QString &serial, const QString &text, bool ok);
    void emulatorQueryResult(const QString &serial, const QString &command, const QString &output);
    void routeProgress(const QString &serial, int point, int count, bool playing);
    // Console output (stdout and stderr merged).
    void consoleOutput(const QString &text);
    // A command the console runs (shown after a shell-style prompt).
    void consoleCommand(const QString &command);
    // How a console command ended (non-zero: shown as an error).
    void consoleExit(int code);
    // A new screen frame for the mirrored device.
    void frameReady(const QString &serial, int frame);

private:
    void parseDevices(const QString &output);
    void fetchDetails(const QString &serial);
    // Fire-and-forget adb call; logs failures, `done` gets stdout on success.
    void runAdb(const QStringList &args, const std::function<void(const QString &)> &done = {},
                int timeoutMs = 30000, const std::function<void(const QString &)> &failed = {});
    // Several console commands in a row; reports the first that fails, or `doneText`.
    void runEmuCommands(const QString &serial, QList<QStringList> commands, const QString &doneText);
    void routeStep();
    struct RoutePoint { double lat, lon, ele; qint64 msec; };
    QList<RoutePoint> m_route;
    int m_routeAt = 0;
    double m_routeSpeed = 1;
    QString m_routeSerial;
    QTimer m_routeTimer;
    void captureNext();
    // scrcpy-server streaming
    QString scrcpyServerPath() const;
    QString scrcpyVersion() const;
    void startStream(const QString &serial);
    void connectStream(int attempt);
    void stopStream();
    void fallbackToScreencap(const QString &why);
    bool sendControl(const QByteArray &msg);
    bool sendKey(const QString &serial, const QString &key, int action);
    bool eventFilter(QObject *watched, QEvent *event) override;

    AppSettings *m_settings;
    QStringList m_stopping;
    void setStopping(const QString &serial, bool on);
    LogModel *m_log;
    AdbScreenProvider *m_screens;
    QTimer m_poll;
    bool m_active = false;
    bool m_polling = false;
    QVariantList m_devices;
    QSet<QString> m_known; // serials seen on the last poll
    bool m_polledOnce = false;
    QHash<QString, QVariantMap> m_details; // by serial
    QHash<QString, qint64> m_detailsAsked; // when details were last fetched (ms since epoch)
    QProcess *m_console = nullptr;
    QStringDecoder m_consoleDecoder{QStringDecoder::Utf8}; // keeps a character split between reads
    QHash<QString, QProcess *> m_audio; // by serial
    QString m_mirrorSerial;
    QProcess *m_capture = nullptr;
    int m_frame = 0;
    QString m_mirrorMode;
    bool m_screenOff = false;
    // While Kryu keeps the screen off: Android turns it on again when the
    // device sleeps or wakes (power button), so watch for that.
    QTimer m_wakeWatch;
    QTimer m_awakeBeat; // tells Keep Awake watchdogs on devices Kryu is still here
    QString m_wakefulness;
    void watchWakefulness();
    void restoreAwake(const QString &serial);
    bool startEmulatorStream(const QString &serial);
    void turnEmulator(const QString &serial, int quarters);
    QProcess *m_server = nullptr;
    QTcpSocket *m_videoSock = nullptr;
    QTcpSocket *m_controlSock = nullptr;
    StreamDecoder *m_decoder = nullptr;
    EmulatorGrpc *m_emu = nullptr; // emulator frames and input over its gRPC endpoint
    QSet<QString> m_noEmuStream;   // emulators whose gRPC stream failed: scrcpy instead
    bool m_emuKeys = true;         // false: the AVD drops gRPC keys, they go through adb
    QList<QStringList> m_inputQueue; // "adb shell input" calls, one at a time, in order
    bool m_inputBusy = false;
    void adbInput(const QStringList &args);
    QThread m_decodeThread;
    quint16 m_forwardPort = 0;
    QString m_streamSerial;
    double m_frameArrived = 0;  // bytes of the newest frame arrived
    double m_frameReceived = 0; // ... and it reached the GUI thread
    double m_inputSent = 0;     // oldest input not yet followed by a frame
    struct Stats {
        int shown = 0, received = 0;
        double display = 0, displayMax = 0, decode = 0;
        int inputs = 0;
        double input = 0;
    } m_stats;
    QTimer m_statsTimer;
    int m_statFps = 0;
    double m_statLatency = -1;
    void publishStats();
    bool m_streamLive = false;
};
