#include "tooldetector.h"

#include "appsettings.h"
#include "logmodel.h"

#include <algorithm>

#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

ToolDetector::ToolDetector(AppSettings *settings, LogModel *log, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_log(log)
{
}

bool ToolDetector::scanning() const { return m_scanning; }
QVariantList ToolDetector::tools() const { return m_tools; }

QString ToolDetector::sdkTool(const QString &relativePath) const
{
    const QString candidate = m_settings->sdkPath() + QLatin1Char('/') + relativePath;
    return QFileInfo::exists(candidate) ? candidate : QString();
}

QString ToolDetector::sdkExecutable(const QString &name) const
{
    // In "system" mode report the PATH executable; otherwise the bundled one.
    if (m_settings->toolsSource() == QLatin1String("system")) {
        const QString sys = findExecutable(name);
        if (!sys.isEmpty())
            return sys;
    }
#ifdef Q_OS_WIN
    const QString exe = name + QStringLiteral(".bat");
#else
    const QString exe = name;
#endif
    return sdkTool(QStringLiteral("cmdline-tools/latest/bin/") + exe);
}

QString ToolDetector::findExecutable(const QString &name) const
{
    return QStandardPaths::findExecutable(name);
}

void ToolDetector::probe(const QString &name, const QString &path)
{
    // Existence check only — running `<tool> --version` synchronously on the
    // GUI thread can block for seconds (e.g. flutter --version).
    m_tools.append(QVariantMap{{"name", name}, {"path", path},
                               {"installed", !path.isEmpty()},
                               {"version", QString()}});
}

void ToolDetector::refresh()
{
    if (m_scanning)
        return;
    m_scanning = true;
    emit scanningChanged();

    m_tools.clear();
    // SDK tools first, then PATH lookup.
    QString adbPath = sdkTool(QStringLiteral("platform-tools/adb"));
    if (m_settings->toolsSource() == QLatin1String("system")) {
        const QString sys = findExecutable(QStringLiteral("adb"));
        if (!sys.isEmpty())
            adbPath = sys;
    }
    probe(QStringLiteral("adb"), adbPath);
    probe(QStringLiteral("sdkmanager"), sdkExecutable(QStringLiteral("sdkmanager")));
    probe(QStringLiteral("avdmanager"), sdkExecutable(QStringLiteral("avdmanager")));
    if (m_settings->toolsSource() == QLatin1String("system")) {
        const QString sys = findExecutable(QStringLiteral("emulator"));
        probe(QStringLiteral("emulator"), sys.isEmpty() ? sdkTool(QStringLiteral("emulator/emulator")) : sys);
    } else {
        probe(QStringLiteral("emulator"), sdkTool(QStringLiteral("emulator/emulator")));
    }

    const struct {
        const char *name;
        const char *exe;
    } pathTools[] = {
        {"java", "java"},
        {"javac", "javac"},
        {"gradle", "gradle"},
        {"flutter", "flutter"},
        {"dart", "dart"},
        {"node", "node"},
        {"npm", "npm"},
    };
    for (const auto &tool : pathTools)
        probe(QString::fromLatin1(tool.name), findExecutable(QString::fromLatin1(tool.exe)));

    m_scanning = false;
    emit scanningChanged();
    emit toolsChanged();
    m_log->info(tr("Tool scan finished: %1 tools found.")
                    .arg(std::count_if(m_tools.begin(), m_tools.end(),
                                       [](const QVariant &v) {
                                           return v.toMap().value(QStringLiteral("installed")).toBool();
                                       })));
}
