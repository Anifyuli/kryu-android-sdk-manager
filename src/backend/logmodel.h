#pragma once

#include <QAbstractListModel>
#include <QVector>

// In-memory log model displayed on the Logs page.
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
    };

    explicit LogModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void add(int level, const QString &message);
    Q_INVOKABLE void debug(const QString &message);
    Q_INVOKABLE void info(const QString &message);
    Q_INVOKABLE void warning(const QString &message);
    Q_INVOKABLE void error(const QString &message);
    Q_INVOKABLE void clear();

private:
    struct Entry {
        int level;
        QString message;
        QString time;
    };

    QVector<Entry> m_entries;
    static constexpr int kMaxEntries = 2000;
};
