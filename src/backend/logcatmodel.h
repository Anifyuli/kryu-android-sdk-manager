#pragma once

#include <QAbstractListModel>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QVector>

class AdbManager;
class QProcess;

// A device's live logcat (`adb logcat -v threadtime`), filtered by level,
// app and text. Every line is kept (up to kMaxLines) so a filter change
// shows the earlier lines too; the view lists only those that match.
class LogcatModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString serial READ serial WRITE setSerial NOTIFY settingsChanged)
    // Reading while true (the Logcat tab shown, the device online).
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY settingsChanged)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY settingsChanged)
    Q_PROPERTY(int minLevel READ minLevel WRITE setMinLevel NOTIFY settingsChanged) // index in "VDIWEF"
    Q_PROPERTY(QString package READ package WRITE setPackage NOTIFY settingsChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY settingsChanged)
    Q_PROPERTY(int total READ total NOTIFY totalChanged) // lines kept, filtered or not

public:
    enum Roles { TimeRole = Qt::UserRole + 1, PidRole, LevelRole, TagRole, MessageRole };
    struct Entry {
        QString time;
        int pid = 0;
        int level = 0; // index in "VDIWEF"
        QString tag, message;
    };

    explicit LogcatModel(AdbManager *adb, QObject *parent = nullptr);
    ~LogcatModel() override;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString serial() const { return m_serial; }
    void setSerial(const QString &serial);
    bool active() const { return m_active; }
    void setActive(bool active);
    bool paused() const { return m_paused; }
    void setPaused(bool paused);
    int minLevel() const { return m_minLevel; }
    void setMinLevel(int level);
    QString package() const { return m_package; }
    void setPackage(const QString &package);
    QString search() const { return m_search; }
    void setSearch(const QString &search);
    int total() const { return int(m_all.size()); }

    // Empties the view (not the device's log buffer).
    Q_INVOKABLE void clear();
    // Puts the visible lines on the clipboard.
    Q_INVOKABLE void copy() const;

    // One `logcat -v threadtime` line; false for others ("--------- beginning of main").
    static bool parseLine(const QString &line, Entry *entry);

signals:
    void settingsChanged();
    void totalChanged();

private:
    void restart();
    void stop();
    void readOutput();
    void pollPids();
    bool matches(const Entry &e) const;
    void refilter();

    AdbManager *m_adb;
    QPointer<QProcess> m_proc, m_pidProc;
    QTimer m_pidTimer;
    QByteArray m_partial; // a line not yet ended
    QVector<Entry> m_all;
    QVector<int> m_shown; // indexes into m_all
    QSet<int> m_pids; // every pid seen for m_package
    QString m_serial, m_package, m_search;
    bool m_active = false, m_paused = false;
    int m_minLevel = 0;
};
