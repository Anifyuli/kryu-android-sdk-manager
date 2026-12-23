#include "logmodel.h"

#include <QDateTime>

LogModel::LogModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int LogModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_entries.size();
}

QVariant LogModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size())
        return {};
    const Entry &entry = m_entries.at(index.row());
    switch (role) {
    case LevelRole: return entry.level;
    case MessageRole: return entry.message;
    case TimeRole: return entry.time;
    case SourceRole: return entry.source;
    }
    return {};
}

QHash<int, QByteArray> LogModel::roleNames() const
{
    return {
        {LevelRole, "level"},
        {MessageRole, "message"},
        {TimeRole, "time"},
        {SourceRole, "source"},
    };
}

void LogModel::add(int level, const QString &message, const QString &source)
{
    if (m_entries.size() >= kMaxEntries) {
        beginRemoveRows({}, 0, 0);
        m_entries.removeFirst();
        endRemoveRows();
    }
    const int row = m_entries.size();
    beginInsertRows({}, row, row);
    m_entries.append({level, message, QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")), source});
    endInsertRows();
}

void LogModel::debug(const QString &message) { add(DebugLevel, message); }
void LogModel::info(const QString &message) { add(InfoLevel, message); }
void LogModel::warning(const QString &message) { add(WarningLevel, message); }
void LogModel::error(const QString &message) { add(ErrorLevel, message); }

void LogModel::clear()
{
    beginResetModel();
    m_entries.clear();
    endResetModel();
}
