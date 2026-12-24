#pragma once

#include <QByteArray>
#include <QFile>
#include <QImage>
#include <QObject>
#include <QTcpSocket>

// The emulator's own gRPC endpoint (what Android Studio's embedded emulator
// uses): frames come straight from the emulator, with no H.264 encoding
// inside the guest, so mirroring runs at the display's rate (60 fps).
// Speaks gRPC over a hand-written cleartext HTTP/2 client and protobuf
// subset: no gRPC or protobuf library needed.
class EmulatorGrpc : public QObject
{
    Q_OBJECT
public:
    // Finds the gRPC port and token of a running "emulator-NNNN" in the
    // emulator's discovery files. False if it has none.
    // keyboard: false when the AVD has no hardware keyboard (hw.keyboard=no):
    // newer images then drop every key sent over gRPC, Home and Back too.
    static bool locate(const QString &serial, int *port, QByteArray *token, bool *keyboard = nullptr);

    EmulatorGrpc(int port, const QByteArray &token, QObject *parent = nullptr);
    ~EmulatorGrpc() override;

    void start();
    // action as scrcpy's: 0 down, 1 up, 2 move. x, y in the frame's pixels
    // (as shown), w, h the frame's size.
    void touch(int action, int x, int y, int w, int h);
    void wheel(int x, int y, int w, int h, int dx, int dy);
    // W3C key value ("Enter", "GoHome", "a"...); down, up, or both (press).
    void key(const QString &key, int type);
    // Printable ASCII only (the emulator types it as a US keyboard).
    void text(const QString &text);

    enum KeyType { KeyDown = 0, KeyUp = 1, KeyPress = 2 };

signals:
    void frame(const QImage &image);
    // The stream ended or never started; why, for the log.
    void closed(const QString &why);

private:
    // Input goes one call at a time: the emulator runs concurrent calls on
    // several threads, so a quick tap's "up" could overtake its "down".
    void call(const char *method, const QByteArray &message, bool coalesce = false);
    void sendNext();
    void request(quint32 stream, const char *method, const QByteArray &message);
    void readSocket();
    void readFrames();
    void end(const QString &why);
    QPoint toPanel(int x, int y, int w, int h) const;

    struct Call { const char *method; QByteArray message; bool coalesce; };
    QList<Call> m_queue;
    int m_port;
    QByteArray m_auth;
    QTcpSocket m_sock;
    QByteArray m_in;      // HTTP/2 bytes not parsed yet
    QByteArray m_buffer;  // gRPC bytes of the screen stream
    quint32 m_callStream = 0; // input call in flight, 0 when none
    quint32 m_nextStream = 3;
    quint32 m_unacked = 0;    // DATA bytes not yet given back (WINDOW_UPDATE)
    bool m_ended = false;
    QFile m_mmap; // shared frame buffer the emulator writes into
    uchar *m_pixels = nullptr;
    qint64 m_mmapSize = 0;
    int m_rotation = 0; // 0 portrait, 1 landscape, 2 reverse portrait, 3 reverse landscape
};
