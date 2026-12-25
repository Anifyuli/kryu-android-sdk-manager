#include "logcatmodel.h"

#include "adbmanager.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QProcess>
#include <QRegularExpression>

namespace {
const QString kLevels = QStringLiteral("VDIWEF");
// ponytail: a fixed cap; older lines are dropped in one go when it's reached.
constexpr int kMaxLines = 50000;
constexpr int kDropLines = 10000;
constexpr int kBacklog = 2000; // lines from before the tab opened
} // namespace

LogcatModel::LogcatModel(AdbManager *adb, QObject *parent) : QAbstractListModel(parent), m_adb(adb)
{
    m_pidTimer.setInterval(2000); // an app that restarts gets a new pid
    connect(&m_pidTimer, &QTimer::timeout, this, &LogcatModel::pollPids);
}

LogcatModel::~LogcatModel()
{
    stop();
}

bool LogcatModel::parseLine(const QString &line, Entry *entry)
{
    // "12-25 06:42:37.136  2877  2899 D SettingsActivity: Switching to fragment"
    static const QRegularExpression re(QStringLiteral(
        "^(\\d\\d-\\d\\d \\d\\d:\\d\\d:\\d\\d\\.\\d+)\\s+(\\d+)\\s+\\d+\\s+([VDIWEFA])\\s(.*?)\\s*: (.*)$"));
    const auto m = re.match(line);
    if (!m.hasMatch())
        return false;
    entry->time = m.captured(1);
    entry->pid = m.captured(2).toInt();
    const QChar level = m.captured(3).at(0);
    entry->level = level == QLatin1Char('A') ? 5 : int(kLevels.indexOf(level)); // Assert as Fatal
    entry->tag = m.captured(4).trimmed();
    entry->message = m.captured(5);
    return true;
}

int LogcatModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_shown.size());
}

QVariant LogcatModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_shown.size())
        return {};
    const Entry &e = m_all.at(m_shown.at(index.row()));
    switch (role) {
    case TimeRole: return e.time;
    case PidRole: return e.pid;
    case LevelRole: return QString(kLevels.at(e.level));
    case TagRole: return e.tag;
    case MessageRole: return e.message;
    }
    return {};
}

QHash<int, QByteArray> LogcatModel::roleNames() const
{
    return {{TimeRole, "time"}, {PidRole, "pid"}, {LevelRole, "level"}, {TagRole, "tag"}, {MessageRole, "message"}};
}

void LogcatModel::setSerial(const QString &serial)
{
    if (serial == m_serial)
        return;
    m_serial = serial;
    m_pids.clear();
    beginResetModel();
    m_all.clear();
    m_shown.clear();
    endResetModel();
    emit totalChanged();
    restart();
    emit settingsChanged();
}

void LogcatModel::setActive(bool active)
{
    if (active == m_active)
        return;
    m_active = active;
    restart();
    emit settingsChanged();
}

void LogcatModel::setPaused(bool paused)
{
    if (paused == m_paused)
        return;
    m_paused = paused;
    if (!paused)
        refilter(); // shows what came in meanwhile
    emit settingsChanged();
}

void LogcatModel::setMinLevel(int level)
{
    if (level == m_minLevel)
        return;
    m_minLevel = level;
    refilter();
    emit settingsChanged();
}

void LogcatModel::setPackage(const QString &package)
{
    const QString p = package.trimmed();
    if (p == m_package)
        return;
    m_package = p;
    m_pids.clear();
    refilter();
    if (m_active && !m_package.isEmpty()) {
        m_pidTimer.start();
        pollPids();
    } else {
        m_pidTimer.stop();
    }
    emit settingsChanged();
}

void LogcatModel::setSearch(const QString &search)
{
    if (search == m_search)
        return;
    m_search = search;
    refilter();
    emit settingsChanged();
}

void LogcatModel::clear()
{
    beginResetModel();
    m_all.clear();
    m_shown.clear();
    endResetModel();
    emit totalChanged();
}

void LogcatModel::copy() const
{
    QString out;
    for (int i : m_shown) {
        const Entry &e = m_all.at(i);
        out += QStringLiteral("%1 %2 %3 %4: %5\n")
                   .arg(e.time, QString::number(e.pid), QString(kLevels.at(e.level)), e.tag, e.message);
    }
    QGuiApplication::clipboard()->setText(out);
}

void LogcatModel::stop()
{
    m_pidTimer.stop();
    if (m_proc) {
        m_proc->disconnect(this);
        m_proc->kill();
        m_proc->waitForFinished(1000);
        delete m_proc;
    }
    m_partial.clear();
}

void LogcatModel::restart()
{
    stop();
    const QString adb = m_adb->adbPath();
    if (!m_active || m_serial.isEmpty() || adb.isEmpty())
        return;
    // Lines already shown come again in the backlog: start from an empty list.
    beginResetModel();
    m_all.clear();
    m_shown.clear();
    endResetModel();
    emit totalChanged();
    auto *p = new QProcess(this);
    m_proc = p;
    connect(p, &QProcess::readyReadStandardOutput, this, &LogcatModel::readOutput);
    p->start(adb, {QStringLiteral("-s"), m_serial, QStringLiteral("logcat"), QStringLiteral("-v"),
                   QStringLiteral("threadtime"), QStringLiteral("-T"), QString::number(kBacklog)});
    if (!m_package.isEmpty()) {
        m_pidTimer.start();
        pollPids();
    }
}

bool LogcatModel::matches(const Entry &e) const
{
    if (e.level < m_minLevel)
        return false;
    if (!m_package.isEmpty() && !m_pids.contains(e.pid))
        return false;
    if (!m_search.isEmpty() && !e.tag.contains(m_search, Qt::CaseInsensitive)
        && !e.message.contains(m_search, Qt::CaseInsensitive))
        return false;
    return true;
}

void LogcatModel::refilter()
{
    beginResetModel();
    m_shown.clear();
    for (int i = 0; i < m_all.size(); ++i)
        if (matches(m_all.at(i)))
            m_shown.append(i);
    endResetModel();
}

void LogcatModel::readOutput()
{
    m_partial += m_proc->readAllStandardOutput();
    const int end = m_partial.lastIndexOf('\n');
    if (end < 0)
        return;
    const QList<QByteArray> lines = m_partial.left(end).split('\n');
    m_partial.remove(0, end + 1);

    QVector<Entry> fresh;
    Entry e;
    for (const QByteArray &raw : lines)
        if (parseLine(QString::fromUtf8(raw).remove(QLatin1Char('\r')), &e))
            fresh.append(e);
    if (fresh.isEmpty())
        return;

    if (m_all.size() + fresh.size() > kMaxLines) {
        m_all.remove(0, qMin(int(m_all.size()), kDropLines + int(fresh.size())));
        m_all += fresh;
        emit totalChanged();
        if (!m_paused)
            refilter();
        else { // indexes moved: drop the paused view's rows that went
            beginResetModel();
            m_shown.clear();
            endResetModel();
        }
        return;
    }
    const int first = int(m_all.size());
    m_all += fresh;
    emit totalChanged();
    if (m_paused)
        return;
    QVector<int> add;
    for (int i = first; i < m_all.size(); ++i)
        if (matches(m_all.at(i)))
            add.append(i);
    if (add.isEmpty())
        return;
    beginInsertRows({}, int(m_shown.size()), int(m_shown.size() + add.size() - 1));
    m_shown += add;
    endInsertRows();
}

void LogcatModel::pollPids()
{
    const QString adb = m_adb->adbPath();
    // The name goes into the device's shell: only a package name's characters.
    static const QRegularExpression valid(QStringLiteral("^[A-Za-z0-9_.]+$"));
    if (m_pidProc || adb.isEmpty() || !valid.match(m_package).hasMatch())
        return;
    auto *p = new QProcess(this);
    m_pidProc = p;
    const QString package = m_package;
    connect(p, &QProcess::finished, this, [this, p, package]() {
        p->deleteLater();
        if (package != m_package)
            return;
        bool grew = false;
        for (const QByteArray &f : p->readAllStandardOutput().simplified().split(' ')) {
            const int pid = f.toInt();
            if (pid > 0 && !m_pids.contains(pid)) {
                m_pids.insert(pid);
                grew = true;
            }
        }
        if (grew && !m_paused)
            refilter(); // the app's earlier lines show too
    });
    p->start(adb, {QStringLiteral("-s"), m_serial, QStringLiteral("shell"), QStringLiteral("pidof"), m_package});
    QTimer::singleShot(5000, p, &QProcess::kill);
}
