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

QString ToolDetector::findExecutable(const QString &name) const
{
    return QStandardPaths::findExecutable(name);
}

void ToolDetector::probe(const QString &name, const QString &path)
{
    QVariantMap entry{{"name", name}, {"path", path}, {"installed", !path.isEmpty()}};
    if (!path.isEmpty()) {
        QProcess process;
        process.start(path, {QStringLiteral("--version")});
        if (process.waitForFinished(4000)) {
            QString out = QString::fromLocal8Bit(process.readAllStandardOutput())
                          + QString::fromLocal8Bit(process.readAllStandardError());
            const QString firstLine = out.section(QLatin1Char('\n'), 0, 0).trimmed();
            entry[QStringLiteral("version")] = firstLine.left(120);
        }
    }
    m_tools.append(entry);
}

void ToolDetector::refresh()
{
    if (m_scanning)
        return;
    m_scanning = true;
    emit scanningChanged();

    m_tools.clear();
    // SDK tools first, then PATH lookup.
    probe(QStringLiteral("adb"), sdkTool(QStringLiteral("platform-tools/adb")));
    probe(QStringLiteral("sdkmanager"), sdkTool(QStringLiteral("cmdline-tools/latest/bin/sdkmanager")));
    probe(QStringLiteral("avdmanager"), sdkTool(QStringLiteral("cmdline-tools/latest/bin/avdmanager")));
    probe(QStringLiteral("emulator"), sdkTool(QStringLiteral("emulator/emulator")));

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
