#include "tooldetector.h"
#include <QRegularExpression>
#include <QSet>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>

#include "appsettings.h"
#include "logmodel.h"

#include <algorithm>

#include <QCollator>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QProcess>
#include <QStandardPaths>

static const QString kLogSource = QStringLiteral("tools"); // Logs page source

namespace {
// Per-tool install recipes. Empty = not offered by that installer.
//   mise:   argument of `mise use -g`        asdf: "plugin version"
//   sdkman: candidate name
//   system package managers: package id(s); brew may use "--cask x",
//   snap "x --classic", scoop "bucket/x" (the bucket is added first).
struct Recipe {
    const char *tool;
    const char *mise = "";
    const char *asdf = "";
    const char *sdkman = "";
    // Linux
    const char *dnf = "";
    const char *apt = "";
    const char *pacman = "";
    const char *zypper = "";
    const char *snap = "";
    // Nix (NixOS and other Nix installs): nixpkgs attribute for the profile
    const char *nix = "";
    // macOS (brew also runs on Linux)
    const char *brew = "";
    const char *port = "";
    // Windows
    const char *winget = "";
    const char *scoop = "";
    const char *choco = "";
};
constexpr Recipe kJava = {.tool = "java", .mise = "java@temurin-21", .asdf = "java latest:temurin-21",
    .sdkman = "java", .dnf = "java-21-openjdk-devel", .apt = "openjdk-21-jdk", .pacman = "jdk21-openjdk",
    .zypper = "java-21-openjdk-devel", .nix = "jdk21", .brew = "--cask temurin@21", .port = "openjdk21-temurin",
    .winget = "EclipseAdoptium.Temurin.21.JDK", .scoop = "java/temurin21-jdk", .choco = "temurin21"};
constexpr Recipe kNode = {.tool = "node", .mise = "node@lts", .asdf = "nodejs lts",
    .dnf = "nodejs npm", .apt = "nodejs npm", .pacman = "nodejs npm", .zypper = "nodejs npm",
    .snap = "node --classic", .nix = "nodejs", .brew = "node", .port = "nodejs22 npm10",
    .winget = "OpenJS.NodeJS.LTS", .scoop = "nodejs-lts", .choco = "nodejs-lts"};
constexpr Recipe kKotlin = {.tool = "kotlin", .mise = "kotlin@latest", .asdf = "kotlin latest",
    .sdkman = "kotlin", .pacman = "kotlin", .snap = "kotlin --classic", .nix = "kotlin", .brew = "kotlin",
    .port = "kotlin", .scoop = "kotlin", .choco = "kotlinc"};
constexpr Recipe kRecipes[] = {
    kJava,
    [] { Recipe r = kJava; r.tool = "javac"; return r; }(),
    {.tool = "gradle", .mise = "gradle@latest", .asdf = "gradle latest", .sdkman = "gradle",
     .pacman = "gradle", .snap = "gradle --classic", .nix = "gradle", .brew = "gradle", .port = "gradle",
     .scoop = "gradle", .choco = "gradle"},
    kKotlin,
    [] { Recipe r = kKotlin; r.tool = "kotlinc"; return r; }(),
    {.tool = "flutter", .mise = "flutter@latest", .asdf = "flutter latest",
     .snap = "flutter --classic", .nix = "flutter", .brew = "--cask flutter", .scoop = "extras/flutter",
     .choco = "flutter"},
    {.tool = "dart", .mise = "dart@latest", .asdf = "dart latest", .pacman = "dart", .nix = "dart",
     .brew = "dart-lang/dart/dart", .winget = "Google.DartSDK", .scoop = "dart", .choco = "dart-sdk"},
    kNode,
    [] { Recipe r = kNode; r.tool = "npm"; return r; }(),
    [] { Recipe r = kNode; r.tool = "npx"; return r; }(),
    {.tool = "yarn", .mise = "yarn@latest", .asdf = "yarn latest", .dnf = "yarnpkg", .pacman = "yarn",
     .nix = "yarn", .brew = "yarn", .port = "yarn", .winget = "Yarn.Yarn", .scoop = "yarn",
     .choco = "yarn"},
    {.tool = "pnpm", .mise = "pnpm@latest", .asdf = "pnpm latest", .pacman = "pnpm", .nix = "pnpm",
     .brew = "pnpm", .winget = "pnpm.pnpm", .scoop = "pnpm", .choco = "pnpm"},
    {.tool = "bun", .mise = "bun@latest", .asdf = "bun latest", .nix = "bun", .brew = "oven-sh/bun/bun",
     .winget = "Oven-sh.Bun", .scoop = "bun"},
    // Fedora/openSUSE don't package it; mise takes Meta's release build.
    {.tool = "watchman", .mise = "github:facebook/watchman@latest", .apt = "watchman",
     .nix = "watchman", .brew = "watchman", .port = "watchman"},
    {.tool = "dotnet", .mise = "dotnet@latest", .asdf = "dotnet-core latest", .dnf = "dotnet-sdk-8.0",
     .apt = "dotnet-sdk-8.0", .pacman = "dotnet-sdk", .snap = "dotnet-sdk --classic",
     .nix = "dotnet-sdk", .brew = "--cask dotnet-sdk", .winget = "Microsoft.DotNet.SDK.8",
     .scoop = "dotnet-sdk", .choco = "dotnet-sdk"},
    {.tool = "cordova", .mise = "npm:cordova@latest"},
    {.tool = "ionic", .mise = "npm:@ionic/cli@latest"},
    {.tool = "cargo", .mise = "rust@latest", .asdf = "rust latest", .dnf = "cargo", .apt = "cargo",
     .pacman = "rust", .zypper = "cargo", .nix = "rustup", .brew = "rust", .port = "rust",
     .winget = "Rustlang.Rustup", .scoop = "rustup", .choco = "rustup.install"},
    {.tool = "go", .mise = "go@latest", .asdf = "golang latest", .dnf = "golang", .apt = "golang-go",
     .pacman = "go", .zypper = "go", .snap = "go --classic", .nix = "go", .brew = "go", .port = "go",
     .winget = "GoLang.Go", .scoop = "go", .choco = "golang"},
};

const Recipe *recipeFor(const QString &tool)
{
    for (const Recipe &r : kRecipes)
        if (tool == QLatin1String(r.tool))
            return &r;
    return nullptr;
}

const char *packageFor(const Recipe &r, const QString &pm)
{
    static const QHash<QString, const char *Recipe::*> fields = {
        {"dnf", &Recipe::dnf}, {"apt", &Recipe::apt}, {"pacman", &Recipe::pacman},
        {"zypper", &Recipe::zypper}, {"snap", &Recipe::snap}, {"nix", &Recipe::nix},
        {"brew", &Recipe::brew},
        {"port", &Recipe::port}, {"winget", &Recipe::winget}, {"scoop", &Recipe::scoop},
        {"choco", &Recipe::choco}};
    const auto field = fields.value(pm);
    return field ? r.*field : "";
}

// System package managers this OS can have, in order of preference.
QStringList osPackageManagers()
{
#if defined(Q_OS_WIN)
    return {QStringLiteral("winget"), QStringLiteral("scoop"), QStringLiteral("choco")};
#elif defined(Q_OS_MACOS)
    return {QStringLiteral("brew"), QStringLiteral("port")};
#else
    QStringList managers = {QStringLiteral("dnf"), QStringLiteral("apt"), QStringLiteral("pacman"),
                            QStringLiteral("zypper"), QStringLiteral("snap"), QStringLiteral("brew")};
#ifndef KRYU_NIX_MANAGED
    // Imperative builds offer Nix too; the declarative Nix build's tools
    // belong to the Nix configuration (see installers()).
    managers << QStringLiteral("nix");
#endif
    return managers;
#endif
}

QString pmLabel(const QString &pm)
{
    static const QHash<QString, QString> labels = {
        {"brew", "Homebrew"}, {"port", "MacPorts"}, {"winget", "winget"}, {"scoop", "Scoop"},
        {"choco", "Chocolatey"}, {"apt", "APT"}, {"dnf", "DNF"}, {"pacman", "pacman"},
        {"zypper", "zypper"}, {"snap", "Snap"}, {"nix", "Nix"}};
    return labels.value(pm, pm);
}

QString dataDir(const char *envVar, const QString &fallback)
{
    const QString env = qEnvironmentVariable(envVar);
    return env.isEmpty() ? QDir::homePath() + fallback : env;
}

// Where dev-env managers put executables. A desktop-launched GUI often lacks
// these in PATH, so detection checks them explicitly.
QStringList extraBinDirs()
{
    const QString home = QDir::homePath();
    QStringList dirs = {
        dataDir("MISE_DATA_DIR", QStringLiteral("/.local/share/mise")) + QStringLiteral("/shims"),
        dataDir("ASDF_DATA_DIR", QStringLiteral("/.asdf")) + QStringLiteral("/shims"),
        home + QStringLiteral("/.local/bin"),
        home + QStringLiteral("/.nix-profile/bin"),
        dataDir("XDG_STATE_HOME", QStringLiteral("/.local/state"))
            + QStringLiteral("/nix/profiles/profile/bin"),
        QStringLiteral("/nix/var/nix/profiles/default/bin"),
        home + QStringLiteral("/.cargo/bin"),
        home + QStringLiteral("/go/bin"),
        home + QStringLiteral("/.pub-cache/bin"),
        home + QStringLiteral("/.bun/bin"),
        home + QStringLiteral("/.dotnet"),
    };
#if defined(Q_OS_WIN)
    const QString local = qEnvironmentVariable("LOCALAPPDATA");
    dirs << local + QStringLiteral("/mise/shims")
         << dataDir("SCOOP", QStringLiteral("/scoop")) + QStringLiteral("/shims")
         << qEnvironmentVariable("ChocolateyInstall", QStringLiteral("C:/ProgramData/chocolatey")) + QStringLiteral("/bin")
         << local + QStringLiteral("/Microsoft/WinGet/Links");
#elif defined(Q_OS_MACOS)
    // Apps started from Finder get a minimal PATH without these.
    dirs << QStringLiteral("/opt/homebrew/bin") << QStringLiteral("/usr/local/bin")
         << QStringLiteral("/opt/local/bin");
#else
    dirs << QStringLiteral("/snap/bin") << QStringLiteral("/home/linuxbrew/.linuxbrew/bin")
         << QStringLiteral("/run/current-system/sw/bin");
#endif
    const QDir sdkman(dataDir("SDKMAN_DIR", QStringLiteral("/.sdkman")) + QStringLiteral("/candidates"));
    for (const QString &c : sdkman.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        dirs << sdkman.absoluteFilePath(c) + QStringLiteral("/current/bin");
    return dirs;
}

QString sdkmanInit()
{
    return dataDir("SDKMAN_DIR", QStringLiteral("/.sdkman")) + QStringLiteral("/bin/sdkman-init.sh");
}

QString shQuote(const QString &value)
{
    return QLatin1Char('\'') + QString(value).replace(QLatin1Char('\''), QStringLiteral("'\\''"))
           + QLatin1Char('\'');
}

#ifdef Q_OS_WIN
// Windows installs run through PowerShell (cmd.exe quoting is unreliable).
QString psQuote(const QString &value)
{
    return QLatin1Char('\'') + QString(value).replace(QLatin1Char('\''), QStringLiteral("''")) + QLatin1Char('\'');
}
QString powershell(const QString &script)
{
    return QStringLiteral("powershell -NoProfile -ExecutionPolicy Bypass -Command \"%1\"").arg(script);
}
#endif
} // namespace

ToolDetector::ToolDetector(AppSettings *settings, LogModel *log, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_log(log)
{
    connect(m_settings, &AppSettings::sdkPathChanged, this, &ToolDetector::refresh);
    connect(m_settings, &AppSettings::toolsSourceChanged, this, &ToolDetector::refresh);
    connect(m_settings, &AppSettings::installerChanged, this, &ToolDetector::refresh);

    // Installer output goes to the Logs page line by line.
    connect(&m_runner, &CommandRunner::outputReceived, this, [this](const QString &text) {
        m_outputBuffer += text;
        int idx;
        while ((idx = m_outputBuffer.indexOf(QLatin1Char('\n'))) >= 0) {
            // Progress bars rewrite the line with \r; keep the final state.
            const QString line = m_outputBuffer.left(idx).section(QLatin1Char('\r'), -1).trimmed();
            m_outputBuffer.remove(0, idx + 1);
            if (!line.isEmpty())
                m_log->info(kLogSource, line);
        }
    });
    connect(&m_runner, &CommandRunner::processError, m_log, [this](const QString &m) { m_log->error(kLogSource, m); });
    connect(&m_runner, &CommandRunner::commandFinished, this, [this](int exitCode, const QString &) {
        const QString tool = m_installing;
        m_installing.clear();
        m_outputBuffer.clear();
        emit installingChanged();
        if (exitCode == 0)
            m_log->info(kLogSource, tr("Installed %1.").arg(tool));
        else
            m_log->error(kLogSource, tr("Installing %1 failed (exit %2). See the log above.").arg(tool).arg(exitCode));
        emit installFinished(tool, exitCode == 0);
        if (!m_installQueue.isEmpty()) {
            const auto next = m_installQueue.takeFirst();
            runInstall(next.first, next.second);
            return; // refresh() after the last one
        }
        refresh();
    });
}

QString ToolDetector::installing() const { return m_installing; }

QStringList ToolDetector::systemPackageManagers() const
{
    QStringList found;
    for (const QString &pm : osPackageManagers())
        if (!findExecutable(pm == QLatin1String("apt") ? QStringLiteral("apt-get") : pm).isEmpty())
            found << pm;
    return found;
}

QVariantList ToolDetector::installers() const
{
    QVariantList list;
#ifdef KRYU_NIX_MANAGED
    // Declarative Nix build: the Nix configuration owns the tools. Offer no
    // imperative installer; installCommand() stays empty, so the Tools page
    // only reports what the configuration provides.
    list << QVariantMap{{"id", "nix"}, {"label", tr("Nix (managed by your configuration)")},
                        {"available", true}, {"bootstrap", QString()}, {"system", true}};
    return list;
#endif
#ifdef Q_OS_WIN
    const QString miseBootstrap = QStringLiteral("winget install -e --accept-source-agreements "
                                                 "--accept-package-agreements --id jdx.mise");
#else
    const QString miseBootstrap = QStringLiteral("curl -fsSL https://mise.run | sh");
#endif
    list << QVariantMap{{"id", "mise"}, {"label", QStringLiteral("mise")},
                        {"available", !findExecutable(QStringLiteral("mise")).isEmpty()},
                        {"bootstrap", miseBootstrap}};
#ifndef Q_OS_WIN
    // asdf and SDKMAN! are POSIX-shell tools (no Windows build).
    const QString brew = findExecutable(QStringLiteral("brew"));
    list << QVariantMap{{"id", "asdf"}, {"label", QStringLiteral("asdf")},
                        {"available", !findExecutable(QStringLiteral("asdf")).isEmpty()},
                        {"bootstrap", !brew.isEmpty() ? QStringLiteral("%1 install asdf").arg(shQuote(brew))
                                                      : QStringLiteral(
                            // Official release binary into ~/.local/bin (asdf >= 0.16 is one Go binary).
                            "set -e; u=$(curl -fsSLI -o /dev/null -w '%{url_effective}' "
                            "https://github.com/asdf-vm/asdf/releases/latest); v=${u##*/}; "
                            "os=$(uname -s | tr A-Z a-z); case $(uname -m) in x86_64|amd64) a=amd64;; "
                            "aarch64|arm64) a=arm64;; *) a=386;; esac; mkdir -p \"$HOME/.local/bin\"; "
                            "curl -fsSL \"https://github.com/asdf-vm/asdf/releases/download/$v/asdf-$v-$os-$a.tar.gz\" "
                            "| tar -xzf - -C \"$HOME/.local/bin\" asdf")}}
         << QVariantMap{{"id", "sdkman"}, {"label", QStringLiteral("SDKMAN!")},
                        {"available", QFileInfo::exists(sdkmanInit())},
                        {"bootstrap", QStringLiteral("curl -s \"https://get.sdkman.io\" | bash")}};
#endif
    // One entry per system package manager present on this OS.
    for (const QString &pm : systemPackageManagers())
        list << QVariantMap{{"id", pm}, {"label", pmLabel(pm)}, {"available", true},
                            {"bootstrap", QString()}, {"system", true}};
    return list;
}

QString ToolDetector::installer() const
{
    const QVariantList list = installers();
    QString chosen = m_settings->installer();
    // Older settings stored "system": take the OS's preferred manager.
    if (chosen == QLatin1String("system") && !systemPackageManagers().isEmpty())
        chosen = systemPackageManagers().constFirst();
    for (const QVariant &v : list) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("id")).toString() == chosen
            && m.value(QStringLiteral("available")).toBool())
            return chosen;
    }
    // Auto: first available, in the order listed (mise preferred).
    for (const QVariant &v : list)
        if (v.toMap().value(QStringLiteral("available")).toBool())
            return v.toMap().value(QStringLiteral("id")).toString();
    return {};
}

// The chosen installer first; if it has no recipe for the tool, the next
// available one that does (e.g. watchman via mise on Fedora).
QString ToolDetector::installCommand(const QString &tool) const
{
    QString cmd = installCommandWith(tool, installer());
    for (const QVariant &v : installers()) {
        if (!cmd.isEmpty())
            break;
        if (v.toMap().value(QStringLiteral("available")).toBool())
            cmd = installCommandWith(tool, v.toMap().value(QStringLiteral("id")).toString());
    }
    return cmd;
}

QString ToolDetector::installCommandWith(const QString &tool, const QString &id) const
{
    const Recipe *r = recipeFor(tool);
    if (!r)
        return {};
    if (id == QLatin1String("mise")) {
        if (!*r->mise)
            return {};
        if (m_settings->miseDeclareOnly()) {
            // Declarative: only a [tools] line in the global config.
            const QString spec = QLatin1String(r->mise);
            const int at = spec.lastIndexOf(QLatin1Char('@'));
            const QString key = spec.left(at), version = spec.mid(at + 1);
            const QString path = QStringLiteral("tools.") + (key.contains(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")))
                                                                 ? QLatin1Char('"') + key + QLatin1Char('"') : key);
#ifdef Q_OS_WIN
            return powershell(QStringLiteral("& %1 config set --global %2 %3")
                .arg(psQuote(findExecutable(QStringLiteral("mise"))), psQuote(path), psQuote(version)));
#else
            return QStringLiteral("%1 config set --global %2 %3")
                .arg(shQuote(findExecutable(QStringLiteral("mise"))), shQuote(path), shQuote(version));
#endif
        }
        // `mise reshim` so the shims dir (checked by detection) is current.
#ifdef Q_OS_WIN
        return powershell(QStringLiteral("& %1 use -g %2; if ($?) { & %1 reshim }")
            .arg(psQuote(findExecutable(QStringLiteral("mise"))), psQuote(QLatin1String(r->mise))));
#else
        return QStringLiteral("%1 use -g %2 && %1 reshim")
            .arg(shQuote(findExecutable(QStringLiteral("mise"))), shQuote(QLatin1String(r->mise)));
#endif
    }
    if (id == QLatin1String("asdf")) {
        if (!*r->asdf)
            return {};
        const QString plugin = QString::fromLatin1(r->asdf).section(QLatin1Char(' '), 0, 0);
        const QString version = QString::fromLatin1(r->asdf).section(QLatin1Char(' '), 1);
        // asdf >= 0.16 uses `set --home`; older releases `global`.
        return QStringLiteral("A=%3; $A plugin add %1 2>/dev/null; $A install %1 %2 && "
                              "($A set --home %1 %2 2>/dev/null || $A global %1 %2)")
            .arg(plugin, version, shQuote(findExecutable(QStringLiteral("asdf"))));
    }
    if (id == QLatin1String("sdkman")) {
        if (!*r->sdkman)
            return {};
        // sdk is a bash function; `yes` answers "set as default?".
        return QStringLiteral("SDKMAN_INIT=%1 bash -c '. \"$SDKMAN_INIT\" && yes | sdk install %2'")
            .arg(shQuote(sdkmanInit()), QLatin1String(r->sdkman));
    }
    // System package managers: elevation and quoting per OS.
    const char *pkg = packageFor(*r, id);
    if (!*pkg)
        return {};
    const QString p = QLatin1String(pkg);
    const QString exe = findExecutable(id == QLatin1String("apt") ? QStringLiteral("apt-get") : id);
#if defined(Q_OS_WIN)
    if (id == QLatin1String("winget")) // winget asks for UAC itself
        return QStringLiteral("winget install -e --accept-source-agreements --accept-package-agreements --id %1").arg(p);
    if (id == QLatin1String("scoop")) { // per-user, no elevation
        const QString bucket = p.contains(QLatin1Char('/')) ? p.section(QLatin1Char('/'), 0, 0) : QString();
        return powershell((bucket.isEmpty() ? QString() : QStringLiteral("scoop bucket add %1; ").arg(bucket))
                          + QStringLiteral("scoop install %1").arg(p));
    }
    if (id == QLatin1String("choco")) // needs an elevated shell
        return powershell(QStringLiteral("Start-Process -Wait -Verb RunAs %1 -ArgumentList 'install -y %2'")
                              .arg(psQuote(exe), p));
#elif defined(Q_OS_MACOS)
    if (id == QLatin1String("brew"))
        return QStringLiteral("%1 install %2").arg(shQuote(exe), p);
    if (id == QLatin1String("port")) // sudo through the macOS admin prompt
        return QStringLiteral("osascript -e %1")
            .arg(shQuote(QStringLiteral("do shell script \"%1 install %2\" with administrator privileges").arg(exe, p)));
#else
    if (id == QLatin1String("brew"))
        return QStringLiteral("%1 install %2").arg(shQuote(exe), p);
    // Root via polkit's graphical prompt.
    if (id == QLatin1String("dnf")) return QStringLiteral("pkexec dnf install -y %1").arg(p);
    if (id == QLatin1String("apt")) return QStringLiteral("pkexec apt-get install -y %1").arg(p);
    if (id == QLatin1String("pacman")) return QStringLiteral("pkexec pacman -S --needed --noconfirm %1").arg(p);
    if (id == QLatin1String("zypper")) return QStringLiteral("pkexec zypper --non-interactive install %1").arg(p);
    if (id == QLatin1String("snap")) return QStringLiteral("pkexec snap install %1").arg(p);
#ifndef KRYU_NIX_MANAGED
    // Per-user profile: no root, so no pkexec (NixOS and other Nix installs).
    // Compiled out of the declarative Nix build.
    if (id == QLatin1String("nix"))
        return QStringLiteral("%1 profile install nixpkgs#%2").arg(shQuote(exe), p);
#endif
#endif
    return {};
}

void ToolDetector::runInstall(const QString &label, const QString &command)
{
    if (!m_installing.isEmpty() || m_runner.busy()) {
        for (const auto &queued : std::as_const(m_installQueue))
            if (queued.first == label)
                return; // already waiting
        if (label == m_installing)
            return;
        m_installQueue.append({label, command});
        m_log->info(kLogSource, tr("%1 is queued: it installs when the current installation ends.").arg(label));
        emit installingChanged();
        return;
    }
    m_installing = label;
    emit installingChanged();
    m_log->info(kLogSource, tr("Installing %1: %2").arg(label, command));
    m_runner.runShell(command, QDir::homePath());
}

void ToolDetector::install(const QString &tool)
{
    const QString command = installCommand(tool);
    if (command.isEmpty()) {
        m_log->warning(kLogSource, tr("%1 cannot be installed with %2.").arg(tool, installer()));
        return;
    }
    runInstall(tool, command);
}

void ToolDetector::bootstrapInstaller(const QString &id)
{
    for (const QVariant &v : installers()) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("id")).toString() != id)
            continue;
        const QString command = m.value(QStringLiteral("bootstrap")).toString();
        if (!command.isEmpty()) {
            m_settings->setInstaller(id);
            runInstall(m.value(QStringLiteral("label")).toString(), command);
        }
        return;
    }
}

// mise's global config: MISE_GLOBAL_CONFIG_FILE, else config.toml in
// MISE_CONFIG_DIR / $XDG_CONFIG_HOME/mise / ~/.config/mise (all OSes).
QString ToolDetector::miseConfigFile() const
{
    QString file = qEnvironmentVariable("MISE_GLOBAL_CONFIG_FILE");
    if (file.isEmpty()) {
        QString dir = qEnvironmentVariable("MISE_CONFIG_DIR");
        if (dir.isEmpty())
            dir = dataDir("XDG_CONFIG_HOME", QStringLiteral("/.config")) + QStringLiteral("/mise");
        file = dir + QStringLiteral("/config.toml");
    }
    return QDir::toNativeSeparators(file);
}

void ToolDetector::installDeclared()
{
    const QString mise = findExecutable(QStringLiteral("mise"));
    if (mise.isEmpty())
        return;
#ifdef Q_OS_WIN
    runInstall(QStringLiteral("mise install"), powershell(QStringLiteral("& %1 install; if ($?) { & %1 reshim }").arg(psQuote(mise))));
#else
    runInstall(QStringLiteral("mise install"), QStringLiteral("%1 install && %1 reshim").arg(shQuote(mise)));
#endif
}

// What mise knows (`mise ls --json`): tools its global config lists, and
// tools it has installed. A tool mise installed counts as installed even off
// PATH (mise not activated, no shim yet), so Kryu never offers it again.
void ToolDetector::scanMiseConfig()
{
    const QString mise = findExecutable(QStringLiteral("mise"));
    if (mise.isEmpty())
        return;
    auto *p = new QProcess(this);
    p->setWorkingDirectory(QDir::homePath()); // global config, no project's
    connect(p, &QProcess::finished, this, [this, p] {
        p->deleteLater();
        const QJsonObject all = QJsonDocument::fromJson(p->readAllStandardOutput()).object();
        const QString config = QDir::cleanPath(QDir::fromNativeSeparators(miseConfigFile()));
        QHash<QString, QString> installedAt; // key -> install path
        QSet<QString> declared;
        for (auto it = all.begin(); it != all.end(); ++it) {
            for (const QJsonValue &v : it.value().toArray()) {
                if (v[QStringLiteral("installed")].toBool() && !installedAt.contains(it.key()))
                    installedAt.insert(it.key(), v[QStringLiteral("install_path")].toString());
                const QString source = v[QStringLiteral("source")][QStringLiteral("path")].toString();
                if (QDir::cleanPath(QDir::fromNativeSeparators(source)) == config)
                    declared.insert(it.key());
            }
        }
        m_miseMissing = 0;
        QSet<QString> counted;
        for (QVariant &v : m_tools) {
            QVariantMap t = v.toMap();
            const Recipe *r = recipeFor(t.value(QStringLiteral("name")).toString());
            if (!r || !*r->mise)
                continue;
            const QString spec = QLatin1String(r->mise);
            const QString key = spec.left(spec.lastIndexOf(QLatin1Char('@')));
            if (!t.value(QStringLiteral("installed")).toBool() && installedAt.contains(key)) {
                t[QStringLiteral("installed")] = true;
                t[QStringLiteral("path")] = QDir::toNativeSeparators(installedAt.value(key));
                t[QStringLiteral("viaMise")] = true;
            }
            const bool missing = declared.contains(key) && !t.value(QStringLiteral("installed")).toBool();
            t[QStringLiteral("declared")] = declared.contains(key);
            t[QStringLiteral("declaredMissing")] = missing;
            if (missing && !counted.contains(key)) {
                counted.insert(key);
                ++m_miseMissing;
            }
            v = t;
        }
        emit toolsChanged();
    });
    p->start(mise, {QStringLiteral("ls"), QStringLiteral("--json")});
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
    const QString sdk = m_settings->sdkPath();
    const QStringList candidates = {
        sdk + QStringLiteral("/cmdline-tools/latest/bin/") + exe, // Android Studio's copy
        sdk + QStringLiteral("/cmdline-tools/kryu/bin/") + exe,   // installed by Kryu
        sdk + QStringLiteral("/cmdline-tools/bin/") + exe,
        sdk + QStringLiteral("/tools/bin/") + exe,
    };
    for (const QString &candidate : candidates) {
        if (QFileInfo::exists(candidate))
            return candidate;
    }
    const QDir cmdlineDir(sdk + QStringLiteral("/cmdline-tools"));
    if (cmdlineDir.exists()) {
        QStringList versions = cmdlineDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        versions.removeAll(QStringLiteral("latest"));
        std::sort(versions.begin(), versions.end(), std::greater<QString>());
        versions.prepend(QStringLiteral("latest"));
        for (const QString &ver : versions) {
            const QString candidate = cmdlineDir.absoluteFilePath(ver) + QStringLiteral("/bin/") + exe;
            if (QFileInfo::exists(candidate))
                return candidate;
        }
    }
    // Fallback to PATH for robustness.
    return findExecutable(name);
}

QString ToolDetector::findExecutable(const QString &name) const
{
    const QString onPath = QStandardPaths::findExecutable(name);
    return onPath.isEmpty() ? QStandardPaths::findExecutable(name, extraBinDirs()) : onPath;
}

void ToolDetector::probe(const QString &group, const QString &name, const QString &path,
                         const QString &hint)
{
    // Existence check only — running `<tool> --version` synchronously on the
    // GUI thread can block for seconds (e.g. flutter --version).
#ifdef KRYU_NIX_MANAGED
    // Declarative build: missing tools come from the Nix configuration.
    const Recipe *r = recipeFor(name);
    const QString shownHint = r && *r->nix
        ? hint + tr(" Add %1 to programs.kryu-android-sdk-manager.tools and rebuild.").arg(QLatin1String(r->nix))
        : hint;
#else
    const QString shownHint = hint;
#endif
    m_tools.append(QVariantMap{{"group", group}, {"name", name}, {"path", path},
                               {"installed", !path.isEmpty()}, {"hint", shownHint},
                               {"primary", group == QLatin1String("Android SDK")},
                               {"installable", !installCommand(name).isEmpty()},
                               {"version", QString()}});
}

void ToolDetector::refresh()
{
    if (m_scanning)
        return;
    m_scanning = true;
    emit scanningChanged();

    m_tools.clear();
    const bool system = m_settings->toolsSource() == QLatin1String("system");
#ifdef Q_OS_WIN
    const QString exe = QStringLiteral(".exe");
#else
    const QString exe;
#endif
    // Prefer PATH in "system" mode, else the SDK copy (PATH as fallback).
    auto sdkOrPath = [&](const QString &relative, const QString &name) {
        const QString sys = findExecutable(name);
        if (system && !sys.isEmpty())
            return sys;
        const QString bundled = sdkTool(relative + exe);
        return bundled.isEmpty() ? sys : bundled;
    };

    // ---- Primary: what this app manages ----
    const QString sdkGroup = QStringLiteral("Android SDK");
    probe(sdkGroup, QStringLiteral("sdkmanager"), sdkExecutable(QStringLiteral("sdkmanager")),
          tr("Package manager (cmdline-tools)"));
    probe(sdkGroup, QStringLiteral("avdmanager"), sdkExecutable(QStringLiteral("avdmanager")),
          tr("Emulator definitions (cmdline-tools)"));
    probe(sdkGroup, QStringLiteral("adb"), sdkOrPath(QStringLiteral("platform-tools/adb"), QStringLiteral("adb")),
          tr("Device bridge (platform-tools)"));
    probe(sdkGroup, QStringLiteral("fastboot"),
          sdkOrPath(QStringLiteral("platform-tools/fastboot"), QStringLiteral("fastboot")),
          tr("Bootloader tool (platform-tools)"));
    probe(sdkGroup, QStringLiteral("emulator"), sdkOrPath(QStringLiteral("emulator/emulator"), QStringLiteral("emulator")),
          tr("Android Emulator"));
    // Newest build-tools version, e.g. build-tools/35.0.0.
    QString buildTools;
    {
        QStringList versions = QDir(m_settings->sdkPath() + QStringLiteral("/build-tools"))
                                   .entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        QCollator collator;
        collator.setNumericMode(true);
        std::sort(versions.begin(), versions.end(), collator);
        if (!versions.isEmpty())
            buildTools = QStringLiteral("build-tools/") + versions.last() + QLatin1Char('/');
    }
    probe(sdkGroup, QStringLiteral("aapt2"), buildTools.isEmpty() ? QString()
          : sdkTool(buildTools + QStringLiteral("aapt2") + exe), tr("Resource compiler (build-tools)"));
    probe(sdkGroup, QStringLiteral("apksigner"), buildTools.isEmpty() ? QString()
#ifdef Q_OS_WIN
          : sdkTool(buildTools + QStringLiteral("apksigner.bat")),
#else
          : sdkTool(buildTools + QStringLiteral("apksigner")),
#endif
          tr("APK signing (build-tools)"));

    // ---- Supporting toolchains per development stack ----
    const struct {
        const char *group;
        const char *exe;
        const char *hint;
    } pathTools[] = {
        {"Java & Kotlin", "java", QT_TR_NOOP("JDK runtime (Gradle needs JDK 17+)")},
        {"Java & Kotlin", "javac", QT_TR_NOOP("JDK compiler")},
        {"Java & Kotlin", "gradle", QT_TR_NOOP("Optional: projects ship ./gradlew")},
        {"Java & Kotlin", "kotlin", QT_TR_NOOP("Kotlin CLI")},
        {"Java & Kotlin", "kotlinc", QT_TR_NOOP("Kotlin compiler")},
        {"Flutter", "flutter", QT_TR_NOOP("Flutter SDK")},
        {"Flutter", "dart", QT_TR_NOOP("Dart SDK")},
        {"React Native", "node", QT_TR_NOOP("Node.js runtime")},
        {"React Native", "npm", QT_TR_NOOP("Package manager")},
        {"React Native", "npx", QT_TR_NOOP("Runs react-native / expo CLIs")},
        {"React Native", "yarn", QT_TR_NOOP("Alternative package manager")},
        {"React Native", "pnpm", QT_TR_NOOP("Alternative package manager")},
        {"React Native", "bun", QT_TR_NOOP("Alternative runtime")},
        {"React Native", "watchman", QT_TR_NOOP("File watcher used by Metro")},
        {"Other frameworks", "dotnet", QT_TR_NOOP(".NET MAUI")},
        {"Other frameworks", "cordova", QT_TR_NOOP("Apache Cordova")},
        {"Other frameworks", "ionic", QT_TR_NOOP("Ionic / Capacitor")},
        {"Other frameworks", "cargo", QT_TR_NOOP("Rust (Tauri, cargo-ndk)")},
        {"Other frameworks", "go", QT_TR_NOOP("Go (gomobile)")},
    };
    for (const auto &tool : pathTools)
        probe(QString::fromLatin1(tool.group), QString::fromLatin1(tool.exe),
              findExecutable(QString::fromLatin1(tool.exe)), tr(tool.hint));

    m_scanning = false;
    emit scanningChanged();
    emit toolsChanged();
    scanMiseConfig();
    m_log->info(kLogSource, tr("Tool scan finished: %1 tools found.")
                    .arg(std::count_if(m_tools.begin(), m_tools.end(),
                                       [](const QVariant &v) {
                                           return v.toMap().value(QStringLiteral("installed")).toBool();
                                       })));
}
