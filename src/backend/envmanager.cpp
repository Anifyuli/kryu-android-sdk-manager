#include "envmanager.h"

#include "appsettings.h"
#include "logmodel.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QTextStream>

namespace {
const QString kBeginMark = QStringLiteral("# >>> kryu-android-sdk-manager >>>");
const QString kEndMark = QStringLiteral("# <<< kryu-android-sdk-manager <<<");
const QString kBeginMarkPs = QStringLiteral("# >>> kryu-android-sdk-manager >>>");
const QString kEndMarkPs = QStringLiteral("# <<< kryu-android-sdk-manager <<<");
}

EnvManager::EnvManager(AppSettings *settings, LogModel *log, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_log(log)
{
    connect(m_settings, &AppSettings::sdkPathChanged, this, &EnvManager::variablesChanged);
    connect(m_settings, &AppSettings::javaHomeChanged, this, &EnvManager::variablesChanged);
}

QVector<EnvManager::EnvVar> EnvManager::envVars() const
{
    QVector<EnvVar> vars;
    const QString sdk = m_settings->sdkPath();
    if (!sdk.isEmpty()) {
        vars.append({QStringLiteral("ANDROID_HOME"), sdk,
                     QStringLiteral("Android SDK root")});
        vars.append({QStringLiteral("ANDROID_SDK_ROOT"), sdk,
                     QStringLiteral("Android SDK root (legacy)")});
    }
    if (!m_settings->javaHome().isEmpty()) {
        vars.append({QStringLiteral("JAVA_HOME"), m_settings->javaHome(),
                     QStringLiteral("Java home for Gradle/Android builds")});
    }
    return vars;
}

QVariantList EnvManager::variables() const
{
    QVariantList list;
    for (const EnvVar &v : envVars())
        list.append(QVariantMap{{"name", v.name}, {"value", v.value},
                                {"description", v.description}});
    return list;
}

QVariantList EnvManager::shells() const
{
    return {
        QVariantMap{{"id", QStringLiteral("bash")}, {"label", QStringLiteral("Bash (~/.bashrc)")}},
        QVariantMap{{"id", QStringLiteral("zsh")}, {"label", QStringLiteral("Zsh (~/.zshrc)")}},
        QVariantMap{{"id", QStringLiteral("fish")}, {"label", QStringLiteral("Fish (~/.config/fish/config.fish)")}},
        QVariantMap{{"id", QStringLiteral("powershell")}, {"label", QStringLiteral("PowerShell (profile.ps1)")}},
    };
}

QString EnvManager::shellQuote(const QString &value) const
{
    return QLatin1Char('\'') + QString(value).replace(QLatin1Char('\''), QStringLiteral("'\\''"))
           + QLatin1Char('\'');
}

QString EnvManager::profilePathFor(const QString &shell) const
{
    const QString home = QDir::homePath();
    if (shell == QLatin1String("bash"))
        return home + QStringLiteral("/.bashrc");
    if (shell == QLatin1String("zsh"))
        return home + QStringLiteral("/.zshrc");
    if (shell == QLatin1String("fish"))
        return home + QStringLiteral("/.config/fish/config.fish");
    if (shell == QLatin1String("powershell"))
        return home + QStringLiteral("/.config/powershell/Microsoft.PowerShell_profile.ps1");
    return {};
}

QString EnvManager::blockFor(const QString &shell) const
{
    const QString sdk = m_settings->sdkPath();
    QStringList lines;

    if (shell == QLatin1String("fish")) {
        lines << kBeginMark;
        if (!sdk.isEmpty()) {
            lines << QStringLiteral("set -gx ANDROID_HOME %1").arg(shellQuote(sdk));
            lines << QStringLiteral("set -gx ANDROID_SDK_ROOT %1").arg(shellQuote(sdk));
            lines << QStringLiteral("fish_add_path %1/platform-tools %1/cmdline-tools/latest/bin %1/emulator")
                         .arg(shellQuote(sdk));
        }
        if (!m_settings->javaHome().isEmpty())
            lines << QStringLiteral("set -gx JAVA_HOME %1").arg(shellQuote(m_settings->javaHome()));
        lines << kEndMark;
        return lines.join(QLatin1Char('\n'));
    }

    if (shell == QLatin1String("powershell")) {
        lines << kBeginMarkPs;
        if (!sdk.isEmpty()) {
            lines << QStringLiteral("$env:ANDROID_HOME = %1").arg(shellQuote(sdk));
            lines << QStringLiteral("$env:ANDROID_SDK_ROOT = %1").arg(shellQuote(sdk));
            const QString pathEntries =
                sdk + QStringLiteral("/platform-tools;") + sdk
                + QStringLiteral("/cmdline-tools/latest/bin;") + sdk + QStringLiteral("/emulator");
            lines << QStringLiteral("$env:PATH = \"%1;$env:PATH\"").arg(pathEntries);
        }
        if (!m_settings->javaHome().isEmpty())
            lines << QStringLiteral("$env:JAVA_HOME = %1").arg(shellQuote(m_settings->javaHome()));
        lines << kEndMarkPs;
        return lines.join(QLatin1Char('\n'));
    }

    // POSIX shells: bash, zsh.
    lines << kBeginMark;
    if (!sdk.isEmpty()) {
        lines << QStringLiteral("export ANDROID_HOME=%1").arg(shellQuote(sdk));
        lines << QStringLiteral("export ANDROID_SDK_ROOT=%1").arg(shellQuote(sdk));
        lines << QStringLiteral("export PATH=\"%1/platform-tools:%1/cmdline-tools/latest/bin:%1/emulator:$PATH\"")
                     .arg(sdk);
    }
    if (!m_settings->javaHome().isEmpty())
        lines << QStringLiteral("export JAVA_HOME=%1").arg(shellQuote(m_settings->javaHome()));
    lines << kEndMark;
    return lines.join(QLatin1Char('\n'));
}

QString EnvManager::scriptForShell(const QString &shell) const
{
    return blockFor(shell);
}

QString EnvManager::exportScript() const
{
    return blockFor(QStringLiteral("bash"));
}

bool EnvManager::upsertBlock(const QString &path, const QString &block,
                             const QString &commentPrefix)
{
    QFile file(path);
    QString content;
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        content = QString::fromUtf8(file.readAll());
        file.close();
    }

    const int begin = content.indexOf(kBeginMark);
    const int end = content.indexOf(kEndMark);
    if (begin >= 0 && end > begin) {
        const int endOfLine = content.indexOf(QLatin1Char('\n'), end);
        const int removeEnd = endOfLine >= 0 ? endOfLine + 1 : content.size();
        content.replace(begin, removeEnd - begin, block + QLatin1Char('\n'));
    } else {
        if (!content.isEmpty() && !content.endsWith(QLatin1Char('\n')))
            content += QLatin1Char('\n');
        content += QLatin1Char('\n') + block + QLatin1Char('\n');
    }

    QDir().mkpath(QFileInfo(path).absolutePath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        m_log->error(tr("Cannot write %1").arg(path));
        return false;
    }
    file.write(content.toUtf8());
    file.close();
    return true;
}

void EnvManager::applyToShell(const QString &shell)
{
    const QString path = profilePathFor(shell);
    if (path.isEmpty()) {
        m_log->warning(tr("Unknown shell '%1'.").arg(shell));
        return;
    }
    if (upsertBlock(path, blockFor(shell), QString()))
        m_log->info(tr("Environment updated in %1").arg(path));
}

void EnvManager::applyAll()
{
    for (const QVariant &entry : shells()) {
        const QString id = entry.toMap().value(QStringLiteral("id")).toString();
        applyToShell(id);
    }
}

QVariantList EnvManager::detectJdks() const
{
    QVariantList list;
    const QDir jvmDir(QStringLiteral("/usr/lib/jvm"));
    if (jvmDir.exists()) {
        const QStringList entries = jvmDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &entry : entries) {
            const QString javaBin = jvmDir.absoluteFilePath(entry + QStringLiteral("/bin/java"));
            if (QFileInfo::exists(javaBin))
                list.append(QVariantMap{{"name", entry}, {"path", jvmDir.absoluteFilePath(entry)}});
        }
    }
    // Also check alternatives and common locations.
    const QStringList candidates = {
        QStringLiteral("/usr/lib/jvm/default"),
        QDir::homePath() + QStringLiteral("/.sdkman/candidates/java/current"),
    };
    for (const QString &candidate : candidates) {
        if (QFileInfo::exists(candidate + QStringLiteral("/bin/java"))) {
            const QString name = QFileInfo(candidate).fileName();
            bool exists = false;
            for (const QVariant &e : list)
                exists = exists || e.toMap().value(QStringLiteral("path")).toString() == candidate;
            if (!exists)
                list.append(QVariantMap{{"name", name}, {"path", candidate}});
        }
    }
    return list;
}

QString EnvManager::detectJavaHome() const
{
    QProcess process;
    process.start(QStringLiteral("java"),
                  {QStringLiteral("-XshowSettings:properties"), QStringLiteral("-version")});
    if (!process.waitForFinished(5000))
        return {};
    const QString out = QString::fromLocal8Bit(process.readAllStandardError())
                        + QString::fromLocal8Bit(process.readAllStandardOutput());
    static const QRegularExpression re(QStringLiteral("java\\.home\\s*=\\s*(.+)"));
    const QRegularExpressionMatch match = re.match(out);
    return match.hasMatch() ? match.captured(1).trimmed() : QString();
}
