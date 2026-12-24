#pragma once

#include <QAbstractListModel>
#include <QVector>

// In-memory log model displayed on the Logs page. Each entry names its
// source: sdk, emulator, devices, tools, environment or app.
class LogModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Level { DebugLevel = 0, InfoLevel, WarningLevel, ErrorLevel };
    Q_ENUM(Level)

    enum Roles {
        LevelRole = Qt::UserRole + 1,
        MessageRole,
        TimeRole,
        SourceRole,
    };

    explicit LogModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void add(int level, const QString &message, const QString &source = QStringLiteral("app"));
    Q_INVOKABLE void debug(const QString &message);
    Q_INVOKABLE void info(const QString &message);
    Q_INVOKABLE void warning(const QString &message);
    Q_INVOKABLE void error(const QString &message);
    // Same, with the source (C++ callers).
    void debug(const QString &source, const QString &message) { add(DebugLevel, message, source); }
    void info(const QString &source, const QString &message) { add(InfoLevel, message, source); }
    void warning(const QString &source, const QString &message) { add(WarningLevel, message, source); }
    void error(const QString &source, const QString &message) { add(ErrorLevel, message, source); }
    Q_INVOKABLE void clear();

private:
    struct Entry {
        int level;
        QString message;
        QString time;
        QString source;
    };

    QVector<Entry> m_entries;
    static constexpr int kMaxEntries = 2000;
};

#include <QSortFilterProxyModel>

#include <functional>

// The Logs page's view of LogModel: level, source and text filters. A
// proxy keeps the list incremental (one row in, one row out) where
// re-filtering every row in QML rebuilt the whole list on each new line.
class LogFilterModel : public QSortFilterProxyModel
{
    Q_OBJECT
    Q_PROPERTY(int level READ level WRITE setLevel NOTIFY filterChanged)       // -1 = all
    Q_PROPERTY(QString source READ source WRITE setSource NOTIFY filterChanged) // "" = all
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY filterChanged)
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;
    int level() const { return m_level; }
    void setLevel(int level);
    QString source() const { return m_source; }
    void setSource(const QString &source);
    QString search() const { return m_search; }
    void setSearch(const QString &search);

signals:
    void filterChanged();

protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override;

private:
    void refilter(const std::function<void()> &set);
    int m_level = -1;
    QString m_source, m_search;
};
