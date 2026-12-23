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
