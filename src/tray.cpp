#include "tray.h"

#include <QGuiApplication>
#include <QMenu>

Tray::Tray(QObject *parent) : QObject(parent), m_menu(new QMenu)
{
    m_icon.setIcon(QGuiApplication::windowIcon());
    m_firstAction = m_menu->addAction(tr("Open Kryu"), this, &Tray::openRequested);
    m_menu->addSeparator();
    m_menu->addAction(tr("Quit and stop downloads"), this, &Tray::quitRequested);
    m_icon.setContextMenu(m_menu);
    connect(&m_icon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
            emit openRequested();
    });
    connect(&m_icon, &QSystemTrayIcon::messageClicked, this, &Tray::openRequested);
}

Tray::~Tray()
{
    delete m_menu;
}

void Tray::setVisible(bool visible)
{
    if (visible == m_icon.isVisible())
        return;
    if (visible && m_icon.icon().isNull())
        m_icon.setIcon(QGuiApplication::windowIcon()); // set by main() after the Tray was made
    m_icon.setVisible(visible);
    emit visibleChanged();
}

void Tray::setToolTip(const QString &text)
{
    if (text == m_icon.toolTip())
        return;
    m_icon.setToolTip(text);
    emit toolTipChanged();
}

// Greyed-out lines above "Open Kryu", then a separator.
void Tray::setStatus(const QStringList &lines)
{
    if (lines == m_status)
        return;
    m_status = lines;
    qDeleteAll(m_statusActions);
    m_statusActions.clear();
    for (const QString &line : lines) {
        auto *action = new QAction(line, m_menu);
        action->setEnabled(false);
        m_menu->insertAction(m_firstAction, action);
        m_statusActions.append(action);
    }
    if (!lines.isEmpty())
        m_statusActions.append(m_menu->insertSeparator(m_firstAction));
    emit statusChanged();
}

void Tray::notify(const QString &title, const QString &message, bool error)
{
    // Messages go through the tray icon (Windows needs it shown).
    if (!m_icon.isVisible())
        setVisible(true);
    if (error)
        m_icon.showMessage(title, message, QSystemTrayIcon::Warning, 8000);
    else
        m_icon.showMessage(title, message, QGuiApplication::windowIcon(), 8000);
}
