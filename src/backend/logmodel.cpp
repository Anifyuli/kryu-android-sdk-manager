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

// Qt 6.9 brackets a filter change; 6.8 (the Windows/macOS release builds)
// only has invalidateFilter().
void LogFilterModel::refilter(const std::function<void()> &set)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    beginFilterChange();
    set();
    endFilterChange();
#else
    set();
    invalidateFilter();
#endif
    emit filterChanged();
}

void LogFilterModel::setLevel(int level)
{
    if (m_level != level)
        refilter([&] { m_level = level; });
}

void LogFilterModel::setSource(const QString &source)
{
    if (m_source != source)
        refilter([&] { m_source = source; });
}

void LogFilterModel::setSearch(const QString &search)
{
    const QString s = search.trimmed();
    if (m_search != s)
        refilter([&] { m_search = s; });
}

bool LogFilterModel::filterAcceptsRow(int row, const QModelIndex &parent) const
{
    const QModelIndex i = sourceModel()->index(row, 0, parent);
    if (m_level >= 0 && i.data(LogModel::LevelRole).toInt() != m_level)
        return false;
    if (!m_source.isEmpty() && i.data(LogModel::SourceRole).toString() != m_source)
        return false;
    return m_search.isEmpty() || i.data(LogModel::MessageRole).toString().contains(m_search, Qt::CaseInsensitive);
}
