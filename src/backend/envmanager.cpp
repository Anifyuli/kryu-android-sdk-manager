#include "envmanager.h"

#include "appsettings.h"
#include "logmodel.h"

#include <algorithm>

#include <QCollator>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTextStream>

static const QString kLogSource = QStringLiteral("environment"); // Logs page source

namespace {
const QString kBeginMark = QStringLiteral("# >>> kryu-android-sdk-manager >>>");
const QString kEndMark = QStringLiteral("# <<< kryu-android-sdk-manager <<<");

QString readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QString::fromUtf8(file.readAll());
}

QString xdgConfigHome()
{
    const QString env = qEnvironmentVariable("XDG_CONFIG_HOME");
    return env.isEmpty() ? QDir::homePath() + QStringLiteral("/.config") : env;
}

// mise's global config dir: MISE_CONFIG_DIR, else $XDG_CONFIG_HOME/mise,
// else ~/.config/mise (%USERPROFILE%\.config\mise on Windows too).
QString miseConfigDir()
{
    const QString dir = qEnvironmentVariable("MISE_CONFIG_DIR");
    return dir.isEmpty() ? xdgConfigHome() + QStringLiteral("/mise") : dir;
}

// TOML string: literal ('...', no escapes: Windows paths stay readable),
// basic with escapes only when the value has a quote.
QString tomlString(const QString &s)
{
    if (!s.contains(QLatin1Char('\'')) && !s.contains(QLatin1Char('\n')))
        return QLatin1Char('\'') + s + QLatin1Char('\'');
    QString e = s;
    e.replace(QLatin1Char('\\'), QStringLiteral("\\\\")).replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QLatin1Char('"') + e + QLatin1Char('"');
}

// Newest entry of a versioned directory ("ndk/26.1.10909125", ...).
QString newestSubdir(const QString &dir)
{
    QStringList entries = QDir(dir).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    if (entries.isEmpty())
        return {};
    QCollator collator;
    collator.setNumericMode(true);
    std::sort(entries.begin(), entries.end(), collator);
    return dir + QLatin1Char('/') + entries.last();
}
} // namespace

EnvManager::EnvManager(AppSettings *settings, LogModel *log, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_log(log)
{
    connect(m_settings, &AppSettings::sdkPathChanged, this, &EnvManager::changed);
    connect(m_settings, &AppSettings::javaHomeChanged, this, &EnvManager::changed);
}

void EnvManager::refresh()
{
    emit changed();
}

QString EnvManager::ndkHome() const
{
    const QString sdk = m_settings->sdkPath();
    const QString sideBySide = newestSubdir(sdk + QStringLiteral("/ndk"));
    if (!sideBySide.isEmpty())
        return sideBySide;
    const QString bundle = sdk + QStringLiteral("/ndk-bundle");
    return QFileInfo::exists(bundle) ? bundle : QString();
}

QVector<EnvManager::EnvVar> EnvManager::envVars() const
{
    QVector<EnvVar> vars;
    const QString sdk = m_settings->sdkPath();
    if (!sdk.isEmpty()) {
        vars.append({QStringLiteral("ANDROID_HOME"), sdk, tr("Android SDK root")});
        vars.append({QStringLiteral("ANDROID_SDK_ROOT"), sdk, tr("Android SDK root (legacy)")});
        const QString ndk = ndkHome();
        if (!ndk.isEmpty())
            vars.append({QStringLiteral("ANDROID_NDK_HOME"), ndk,
                         tr("NDK for Flutter / React Native / CMake builds")});
    }
    if (!m_settings->javaHome().isEmpty())
        vars.append({QStringLiteral("JAVA_HOME"), m_settings->javaHome(),
                     tr("Java home for Gradle/Android builds")});
    return vars;
}

QVariantList EnvManager::variables() const
{
    // "current" is this process' environment — what a desktop session or the
    // terminal that started Kryu actually exports.
    const QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    QVariantList list;
    for (const EnvVar &v : envVars()) {
        const QString current = env.value(v.name);
        QString status = QStringLiteral("ok");
        if (current.isEmpty())
            status = QStringLiteral("unset");
        else if (QDir::cleanPath(current) != QDir::cleanPath(v.value))
            status = QStringLiteral("differs");
        list.append(QVariantMap{{"name", v.name}, {"value", v.value}, {"current", current},
                                {"status", status}, {"description", v.description}});
    }
    return list;
}

QStringList EnvManager::sdkPathDirs() const
{
    QStringList dirs;
    const QString sdk = m_settings->sdkPath();
    if (!sdk.isEmpty()) {
        const QString studioTools = sdk + QStringLiteral("/cmdline-tools/latest/bin");
        const QString kryuTools = sdk + QStringLiteral("/cmdline-tools/kryu/bin");
        dirs = {sdk + QStringLiteral("/platform-tools"),
                !QFileInfo::exists(studioTools) && QFileInfo::exists(kryuTools) ? kryuTools : studioTools,
                sdk + QStringLiteral("/emulator")};
    }
    // Windows and macOS installs keep `kryu` next to the app, off PATH.
    if (!bundledCompletion(QStringLiteral("bash")).isEmpty()
        || !bundledCompletion(QStringLiteral("powershell")).isEmpty())
        dirs << QDir::toNativeSeparators(QCoreApplication::applicationDirPath());
    return dirs;
}

QString EnvManager::bundledCompletion(const QString &shell) const
{
    const QString name = shell == QLatin1String("powershell") ? QStringLiteral("kryu.ps1")
                       : shell == QLatin1String("fish")       ? QStringLiteral("kryu.fish")
                       : shell == QLatin1String("zsh")        ? QStringLiteral("_kryu")
                                                              : QStringLiteral("kryu.bash");
    const QString app = QCoreApplication::applicationDirPath();
    for (const QString &dir : {app + QStringLiteral("/completions"),                 // Windows
                               app + QStringLiteral("/../Resources/completions")}) { // macOS
        const QFileInfo f(dir + QLatin1Char('/') + name);
        if (f.isFile())
            return QDir::toNativeSeparators(f.canonicalFilePath());
    }
    return {};
}

QVariantList EnvManager::pathEntries() const
{
    QStringList path;
    for (const QString &dir : qEnvironmentVariable("PATH").split(QDir::listSeparator(),
                                                                 Qt::SkipEmptyParts))
        path << QDir::cleanPath(dir);
    QVariantList list;
    for (const QString &dir : sdkPathDirs())
        list.append(QVariantMap{{"dir", dir}, {"inPath", path.contains(QDir::cleanPath(dir))}});
    return list;
}

QVariantList EnvManager::shells() const
{
    const QString loginShell = QFileInfo(qEnvironmentVariable("SHELL")).fileName();
    struct Def { const char *id; const char *exe; QString label; };
    const Def defs[] = {
        {"bash", "bash", tr("Bash")},
        {"zsh", "zsh", tr("Zsh")},
        {"fish", "fish", tr("Fish")},
        {"powershell", "pwsh", tr("PowerShell")},
        // Not a shell: mise's [env], for every shell and tool mise activates.
        {"mise", "mise", tr("mise (config)")},
    };
    QVariantList list;
    for (const Def &d : defs) {
        const QString id = QLatin1String(d.id);
        const QString profile = profilePathFor(id);
        bool installed = !QStandardPaths::findExecutable(QLatin1String(d.exe)).isEmpty();
        if (id == QLatin1String("mise")) // a desktop-started app may lack mise on PATH
            installed = installed || QFileInfo::exists(miseConfigDir());
#ifdef Q_OS_WIN
        if (id == QLatin1String("powershell"))
            installed = true; // Windows PowerShell is always there
#endif
        list.append(QVariantMap{
            {"id", id},
            {"label", d.label},
            {"profile", profile},
            {"installed", installed},
            {"configured", readFile(profile).contains(kBeginMark)},
            {"current", loginShell == QLatin1String(d.exe)},
        });
    }
    return list;
}

QVariantList EnvManager::externalDefinitions() const
{
    const QString home = QDir::homePath();
    QStringList files = {
        home + QStringLiteral("/.bashrc"), home + QStringLiteral("/.bash_profile"),
        home + QStringLiteral("/.profile"), home + QStringLiteral("/.zshrc"),
        home + QStringLiteral("/.zprofile"), home + QStringLiteral("/.zshenv"),
        xdgConfigHome() + QStringLiteral("/fish/config.fish"),
        QStringLiteral("/etc/environment"),
    };
    const QString zdot = qEnvironmentVariable("ZDOTDIR");
    if (!zdot.isEmpty())
        files << zdot + QStringLiteral("/.zshrc") << zdot + QStringLiteral("/.zshenv");
    const auto addDir = [&files](const QString &dir, const QString &glob) {
        const QDir d(dir);
        for (const QString &f : d.entryList({glob}, QDir::Files))
            files << d.absoluteFilePath(f);
    };
    addDir(xdgConfigHome() + QStringLiteral("/fish/conf.d"), QStringLiteral("*.fish"));
    addDir(xdgConfigHome() + QStringLiteral("/environment.d"), QStringLiteral("*.conf"));
    addDir(QStringLiteral("/etc/profile.d"), QStringLiteral("*.sh"));
    files.removeDuplicates();

    static const QRegularExpression re(
        QStringLiteral("\\b(ANDROID_HOME|ANDROID_SDK_ROOT|ANDROID_NDK_HOME|JAVA_HOME)\\b"));
    QVariantList list;
    for (const QString &file : files) {
        const QStringList lines = readFile(file).split(QLatin1Char('\n'));
        bool inBlock = false;
        for (int i = 0; i < lines.size(); ++i) {
            const QString line = lines.at(i).trimmed();
            if (line == kBeginMark) { inBlock = true; continue; }
            if (line == kEndMark) { inBlock = false; continue; }
            if (inBlock || line.startsWith(QLatin1Char('#')) || !re.match(line).hasMatch())
                continue;
            // Only assignments, not reads like "$JAVA_HOME/bin".
            if (!line.contains(QRegularExpression(QStringLiteral(
                    "(export\\s+|set\\s+-\\S*x\\S*\\s+|\\$env:|^)(ANDROID_\\w+|JAVA_HOME)\\s*[= ]"))))
                continue;
            list.append(QVariantMap{{"file", file}, {"line", i + 1}, {"text", line}});
        }
    }
    return list;
}

QString EnvManager::shellQuote(const QString &value) const
{
    return QLatin1Char('\'') + QString(value).replace(QLatin1Char('\''), QStringLiteral("'\\''"))
           + QLatin1Char('\'');
}

QString EnvManager::profilePathFor(const QString &shell) const
{
    const QString home = QDir::homePath();
    if (shell == QLatin1String("bash")) {
#ifdef Q_OS_MACOS
        return home + QStringLiteral("/.bash_profile"); // Terminal.app runs login shells
#else
        return home + QStringLiteral("/.bashrc");
#endif
    }
    if (shell == QLatin1String("zsh")) {
        const QString zdot = qEnvironmentVariable("ZDOTDIR");
        return (zdot.isEmpty() ? home : zdot) + QStringLiteral("/.zshrc");
    }
    if (shell == QLatin1String("fish"))
        return xdgConfigHome() + QStringLiteral("/fish/config.fish");
    if (shell == QLatin1String("mise")) // a file of Kryu's own, next to config.toml
        return miseConfigDir() + QStringLiteral("/conf.d/kryu.toml");
    if (shell == QLatin1String("powershell")) {
#ifdef Q_OS_WIN
        return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
               + QStringLiteral("/PowerShell/Microsoft.PowerShell_profile.ps1");
#else
        return xdgConfigHome() + QStringLiteral("/powershell/Microsoft.PowerShell_profile.ps1");
#endif
    }
    return {};
}

QString EnvManager::blockFor(const QString &shell) const
{
    const QVector<EnvVar> vars = envVars();
    const QStringList dirs = sdkPathDirs();
    QStringList lines{kBeginMark};

    if (shell == QLatin1String("mise")) {
        lines << QStringLiteral("# mise loads this with its global config; Kryu rewrites it on Apply.")
              << QStringLiteral("[env]");
        for (const EnvVar &v : vars)
            lines << QStringLiteral("%1 = %2").arg(v.name, tomlString(v.value));
        if (!dirs.isEmpty()) {
            QStringList quoted;
            for (const QString &d : dirs)
                quoted << tomlString(d);
            lines << QStringLiteral("_.path = [%1]").arg(quoted.join(QStringLiteral(", ")));
        }
        lines << kEndMark;
        return lines.join(QLatin1Char('\n'));
    }
    if (shell == QLatin1String("fish")) {
        for (const EnvVar &v : vars)
            lines << QStringLiteral("set -gx %1 %2").arg(v.name, shellQuote(v.value));
        if (!dirs.isEmpty()) {
            QStringList quoted;
            for (const QString &d : dirs)
                quoted << shellQuote(d);
            lines << QStringLiteral("fish_add_path %1").arg(quoted.join(QLatin1Char(' ')));
        }
    } else if (shell == QLatin1String("powershell")) {
        for (const EnvVar &v : vars)
            lines << QStringLiteral("$env:%1 = %2").arg(v.name, shellQuote(v.value));
        if (!dirs.isEmpty())
            lines << QStringLiteral("$env:PATH = \"%1%2$env:PATH\"")
                         .arg(dirs.join(QDir::listSeparator()), QString(QDir::listSeparator()));
    } else { // POSIX: bash, zsh
        for (const EnvVar &v : vars)
            lines << QStringLiteral("export %1=%2").arg(v.name, shellQuote(v.value));
        if (!dirs.isEmpty())
            lines << QStringLiteral("export PATH=\"%1:$PATH\"").arg(dirs.join(QLatin1Char(':')));
    }

    // Tab completion for `kryu`, when it ships with the app.
    const QString completion = bundledCompletion(shell);
    if (!completion.isEmpty()) {
        const QString q = shellQuote(completion);
        if (shell == QLatin1String("fish"))
            lines << QStringLiteral("test -f %1; and source %1").arg(q);
        else if (shell == QLatin1String("powershell"))
            lines << QStringLiteral("if (Test-Path %1) { . %1 }").arg(q);
        else if (shell == QLatin1String("zsh"))
            // compdef exists once compinit has run (most setups do that).
            lines << QStringLiteral("if (( $+functions[compdef] )); then fpath=(%1 $fpath); "
                                    "autoload -Uz _kryu; compdef _kryu kryu; fi")
                         .arg(shellQuote(QFileInfo(completion).absolutePath()));
        else
            lines << QStringLiteral("[ -f %1 ] && . %1").arg(q);
    }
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

bool EnvManager::upsertBlock(const QString &path, const QString &block)
{
    QString content = readFile(path);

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
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        m_log->error(kLogSource, tr("Cannot write %1").arg(path));
        return false;
    }
    file.write(content.toUtf8());
    return true;
}

void EnvManager::applyToShell(const QString &shell)
{
#ifdef KRYU_NIX_MANAGED
    // Declarative Nix build: the Nix configuration sets the variables
    // (environment.variables / home.sessionVariables); shell profiles are
    // not Kryu's to edit here.
    m_log->warning(kLogSource, tr("Environment is managed by Nix; change your configuration and rebuild."));
    return;
#else
    const QString path = profilePathFor(shell);
    if (path.isEmpty()) {
        m_log->warning(kLogSource, tr("Unknown shell '%1'.").arg(shell));
        return;
    }
    if (upsertBlock(path, blockFor(shell)))
        m_log->info(kLogSource, tr("Environment updated in %1").arg(path));
    emit changed();
#endif
}

void EnvManager::applyAll()
{
    // Only shells that exist on this machine.
    for (const QVariant &entry : shells()) {
        const QVariantMap shell = entry.toMap();
        if (shell.value(QStringLiteral("installed")).toBool())
            applyToShell(shell.value(QStringLiteral("id")).toString());
    }
}

QVariantList EnvManager::findJdks()
{
    const QString home = QDir::homePath();
    QStringList roots; // directories whose children are JDKs
    QStringList direct; // directories that are JDKs themselves
#if defined(Q_OS_MACOS)
    roots << QStringLiteral("/Library/Java/JavaVirtualMachines")
          << home + QStringLiteral("/Library/Java/JavaVirtualMachines");
    direct << QStringLiteral("/Applications/Android Studio.app/Contents/jbr/Contents/Home");
#elif defined(Q_OS_WIN)
    roots << QStringLiteral("C:/Program Files/Java") << QStringLiteral("C:/Program Files/Eclipse Adoptium")
          << QStringLiteral("C:/Program Files/Microsoft");
    direct << QStringLiteral("C:/Program Files/Android/Android Studio/jbr");
#else
    roots << QStringLiteral("/usr/lib/jvm") << QStringLiteral("/usr/java")
          << QStringLiteral("/opt/java");
    direct << QStringLiteral("/opt/android-studio/jbr") << QStringLiteral("/usr/local/android-studio/jbr")
           << home + QStringLiteral("/android-studio/jbr")
           << home + QStringLiteral("/.local/share/JetBrains/Toolbox/apps/android-studio/jbr");
#endif
    roots << home + QStringLiteral("/.jdks") // IntelliJ / Android Studio downloads
          << home + QStringLiteral("/.sdkman/candidates/java")
          << home + QStringLiteral("/.asdf/installs/java")
          << home + QStringLiteral("/.local/share/mise/installs/java");
    const QString envHome = qEnvironmentVariable("JAVA_HOME");
    if (!envHome.isEmpty())
        direct.prepend(envHome);

    QStringList candidates = direct;
    for (const QString &root : roots) {
        const QDir dir(root);
        for (const QString &entry : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QString path = dir.absoluteFilePath(entry);
            // macOS bundles keep the real home under Contents/Home.
            candidates << (QFileInfo::exists(path + QStringLiteral("/Contents/Home"))
                               ? path + QStringLiteral("/Contents/Home") : path);
        }
    }

#ifdef Q_OS_WIN
    const QString javaExe = QStringLiteral("/bin/java.exe");
#else
    const QString javaExe = QStringLiteral("/bin/java");
#endif
    static const QRegularExpression versionRe(QStringLiteral("JAVA_VERSION=\"([^\"]+)\""));
    QStringList seen;
    QVariantList list;
    for (const QString &path : std::as_const(candidates)) {
        if (!QFileInfo::exists(path + javaExe))
            continue;
        const QString canonical = QFileInfo(path).canonicalFilePath();
        if (seen.contains(canonical))
            continue; // symlinks like /usr/lib/jvm/default, sdkman "current"
        seen << canonical;
        const QString version = versionRe.match(readFile(path + QStringLiteral("/release"))).captured(1);
        const QString name = QFileInfo(path).fileName() == QLatin1String("Home")
                                 ? QFileInfo(QFileInfo(path).path()).dir().dirName()
                                 : QFileInfo(path).fileName();
        list.append(QVariantMap{{"name", version.isEmpty() ? name : name + QStringLiteral(" (") + version + QLatin1Char(')')},
                                {"version", version},
                                {"path", path}});
    }
    return list;
}

QString EnvManager::detectJavaHome() const
{
    const QString env = qEnvironmentVariable("JAVA_HOME");
    if (!env.isEmpty() && QFileInfo::exists(env))
        return env;

    QProcess process;
    process.start(QStringLiteral("java"),
                  {QStringLiteral("-XshowSettings:properties"), QStringLiteral("-version")});
    if (process.waitForFinished(5000)) {
        const QString out = QString::fromLocal8Bit(process.readAllStandardError())
                            + QString::fromLocal8Bit(process.readAllStandardOutput());
        static const QRegularExpression re(QStringLiteral("java\\.home\\s*=\\s*(.+)"));
        const QRegularExpressionMatch match = re.match(out);
        if (match.hasMatch())
            return match.captured(1).trimmed();
    }
    // Resolve the java on PATH through symlinks (/usr/bin/java -> .../bin/java).
    const QString java = QStandardPaths::findExecutable(QStringLiteral("java"));
    if (!java.isEmpty()) {
        const QFileInfo real(QFileInfo(java).canonicalFilePath());
        return QDir::cleanPath(real.absolutePath() + QStringLiteral("/.."));
    }
    // Otherwise the first JDK we can find.
    const QVariantList jdks = detectJdks();
    return jdks.isEmpty() ? QString() : jdks.first().toMap().value(QStringLiteral("path")).toString();
}
