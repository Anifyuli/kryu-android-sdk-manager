#pragma once

#include <QList>
#include <QObject>
#include <QStringList>
#include <QSystemTrayIcon>

class QAction;
class QMenu;

// Kryu's icon in the system tray while it downloads or installs: its menu
// shows what runs (with the percentage), it brings the window back, and it
// posts desktop notifications. The window logic (hide on close, quit when
// done) is in Main.qml.
class Tray : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool visible READ isVisible WRITE setVisible NOTIFY visibleChanged)
    Q_PROPERTY(QString toolTip READ toolTip WRITE setToolTip NOTIFY toolTipChanged)
    Q_PROPERTY(QStringList status READ status WRITE setStatus NOTIFY statusChanged) // info lines atop the menu
    Q_PROPERTY(bool available READ available CONSTANT) // a tray exists on this desktop

public:
    explicit Tray(QObject *parent = nullptr);
    ~Tray() override;

    bool isVisible() const { return m_icon.isVisible(); }
    void setVisible(bool visible);
    QString toolTip() const { return m_icon.toolTip(); }
    void setToolTip(const QString &text);
    QStringList status() const { return m_status; }
    void setStatus(const QStringList &lines);
    bool available() const { return QSystemTrayIcon::isSystemTrayAvailable(); }

    Q_INVOKABLE void notify(const QString &title, const QString &message, bool error = false);

signals:
    void visibleChanged();
    void toolTipChanged();
    void statusChanged();
    void openRequested(); // a click on the icon, or "Open Kryu"
    void quitRequested(); // "Quit and stop downloads"

private:
    QSystemTrayIcon m_icon;
    QMenu *m_menu;
    QAction *m_firstAction; // status lines go above it
    QList<QAction *> m_statusActions;
    QStringList m_status;
};
