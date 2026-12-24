#include "appsettings.h"

#include <QColor>
#include <QtGui/qtguiglobal.h> // QT_CONFIG(opengl), QT_CONFIG(vulkan)

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QProcessEnvironment>
#include <QRandomGenerator>
#include <QSettings>
#include <QStandardPaths>

#include "envmanager.h"
#include "javaruntime.h"
#include <QStandardPaths>

namespace {
constexpr auto kOrg = "Kryu";
constexpr auto kApp = "AndroidSdkManager";

QString defaultCmdlineToolsUrl()
{
#if defined(Q_OS_WIN)
    return QStringLiteral(
        "https://dl.google.com/android/repository/commandlinetools-win-13114758_latest.zip");
#elif defined(Q_OS_MACOS)
    return QStringLiteral(
        "https://dl.google.com/android/repository/commandlinetools-mac-13114758_latest.zip");
#else
    return QStringLiteral(
        "https://dl.google.com/android/repository/commandlinetools-linux-13114758_latest.zip");
#endif
}

bool looksLikeSdkRoot(const QString &path)
{
    if (path.isEmpty())
        return false;
    const QFileInfo root(path);
    if (!root.isDir())
        return false;
    // Common SDK markers (any one is enough).
    const QStringList markers = {
        QStringLiteral("platform-tools"),
        QStringLiteral("cmdline-tools"),
        QStringLiteral("platforms"),
        QStringLiteral("emulator"),
        QStringLiteral("build-tools"),
        QStringLiteral("sources"),
    };
    for (const QString &marker : markers) {
        if (QFileInfo::exists(path + QLatin1Char('/') + marker))
            return true;
    }
    return false;
}

QString detectSdkPath()
{
    const QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    const QStringList envKeys = {
        QStringLiteral("ANDROID_HOME"),
        QStringLiteral("ANDROID_SDK_ROOT"),
        QStringLiteral("ANDROID_SDK_HOME"), // rare, but seen in the wild
    };
    for (const QString &key : envKeys) {
        const QString value = env.value(key).trimmed();
        if (looksLikeSdkRoot(value))
            return QDir::cleanPath(value);
    }
    // No env var pointing to a real SDK: probe common locations.
    const QString home = QDir::homePath();
    const QStringList candidates = {
        home + QStringLiteral("/Android/Sdk"),
        home + QStringLiteral("/Android/sdk"),
        home + QStringLiteral("/.android/sdk"),
        home + QStringLiteral("/android-sdk"),
        QStringLiteral("/opt/android-sdk"),
        QStringLiteral("/usr/lib/android-sdk"),
    };
    for (const QString &candidate : candidates) {
        if (looksLikeSdkRoot(candidate))
            return QDir::cleanPath(candidate);
    }
    // Fall back to ANDROID_HOME even if dir not fully populated yet, else default.
    for (const QString &key : envKeys) {
        const QString value = env.value(key).trimmed();
        if (!value.isEmpty())
            return QDir::cleanPath(value);
    }
    return QDir::cleanPath(home + QStringLiteral("/Android/Sdk"));
}
}

AppSettings::AppSettings(QObject *parent)
    : QObject(parent)
{
    load();
    m_startRenderer = m_renderer;
    applyJava();
}

// sdkmanager and avdmanager are Java programs started by Kryu: they get
// the chosen Java through Kryu's own environment (JAVA_HOME, and its bin
// first on PATH).
void AppSettings::applyJava()
{
    static const QByteArray systemJavaHome = qgetenv("JAVA_HOME"); // before Kryu changed it
    static QByteArray added; // the bin dir Kryu put on PATH last time
#ifdef Q_OS_WIN
    const QString javaExe = QStringLiteral("/bin/java.exe");
#else
    const QString javaExe = QStringLiteral("/bin/java");
#endif
    auto valid = [&javaExe](const QString &home) { return !home.isEmpty() && QFileInfo::exists(home + javaExe); };

    QByteArray path = qgetenv("PATH");
    const QByteArray sep(1, QDir::listSeparator().toLatin1());
    if (!added.isEmpty() && path.startsWith(added + sep))
        path = path.mid(added.size() + sep.size());
    added.clear();

    QString home;
    if (m_javaSource == QLatin1String("kryu")) {
        home = JavaRuntime::home();
    } else if (m_javaSource == QLatin1String("custom")) {
        home = valid(QDir::cleanPath(m_javaHome.trimmed())) ? QDir::cleanPath(m_javaHome.trimmed()) : QString();
    } else { // system: its JAVA_HOME, else java on PATH, else a JDK in the usual places
        const QString env = QString::fromLocal8Bit(systemJavaHome);
        const QString onPath = QStandardPaths::findExecutable(QStringLiteral("java"), QString::fromLocal8Bit(path).split(QDir::listSeparator()));
        if (valid(env)) {
            home = env;
        } else if (!onPath.isEmpty()) {
            home = QDir::cleanPath(QFileInfo(QFileInfo(onPath).canonicalFilePath()).absolutePath() + QStringLiteral("/.."));
        } else {
            const QVariantList jdks = EnvManager::findJdks();
            if (!jdks.isEmpty())
                home = jdks.first().toMap().value(QStringLiteral("path")).toString();
        }
    }
    if (valid(home)) {
        qputenv("JAVA_HOME", QDir::toNativeSeparators(home).toLocal8Bit());
        added = QDir::toNativeSeparators(home + QStringLiteral("/bin")).toLocal8Bit();
        path = added + sep + path;
    } else {
        home.clear();
        if (systemJavaHome.isEmpty())
            qunsetenv("JAVA_HOME");
        else
            qputenv("JAVA_HOME", systemJavaHome);
    }
    qputenv("PATH", path);
    if (home != m_toolsJava) {
        m_toolsJava = home;
        emit javaChanged();
    }
}

QStringList AppSettings::renderers() const
{
    QStringList list;
#if defined(Q_OS_WIN)
    list << QStringLiteral("d3d11") << QStringLiteral("d3d12");
#elif defined(Q_OS_MACOS)
    list << QStringLiteral("metal");
#endif
#if QT_CONFIG(opengl)
    list << QStringLiteral("opengl");
#endif
#if QT_CONFIG(vulkan) && !defined(Q_OS_WIN) && !defined(Q_OS_MACOS)
    list << QStringLiteral("vulkan");
#endif
    list << QStringLiteral("software");
    return list;
}

void AppSettings::setRenderer(const QString &renderer)
{
    if (m_renderer == renderer)
        return;
    m_renderer = renderer;
    save();
    emit rendererChanged();
}

void AppSettings::setCmdlineToolsSource(const QString &source)
{
    if (m_cmdlineToolsSource == source)
        return;
    m_cmdlineToolsSource = source;
    save();
    emit cmdlineToolsUrlChanged();
}

void AppSettings::setJavaSource(const QString &source)
{
    if (m_javaSource == source)
        return;
    m_javaSource = source;
    save();
    applyJava();
    emit javaChanged();
}

void AppSettings::load()
{
    QSettings settings(kOrg, kApp);
    // Environment overrides (set by the Nix module) win over QSettings and
    // pin the matching field; the QML side disables those controls.
    const QString envSdkPath = qEnvironmentVariable("KRYU_SDK_PATH");
    const QString envJavaHome = qEnvironmentVariable("KRYU_JAVA_HOME");
    const QString envInstaller = qEnvironmentVariable("KRYU_INSTALLER");
    const QString envToolsSource = qEnvironmentVariable("KRYU_TOOLS_SOURCE");
    m_sdkPathOverridden = !envSdkPath.isEmpty();
    m_javaHomeOverridden = !envJavaHome.isEmpty();
    m_installerOverridden = !envInstaller.isEmpty();
    m_toolsSourceOverridden = envToolsSource == QLatin1String("kryu")
        || envToolsSource == QLatin1String("system");

    const QString detected = detectSdkPath();
    m_sdkPath = m_sdkPathOverridden ? envSdkPath
                                    : settings.value(QStringLiteral("sdkPath"), detected).toString();
    // If stored path is empty or clearly bogus, prefer detected.
    if (!m_sdkPathOverridden && m_sdkPath.trimmed().isEmpty())
        m_sdkPath = detected;
    m_javaHome = m_javaHomeOverridden ? envJavaHome
                                      : settings.value(QStringLiteral("javaHome")).toString();
    m_cmdlineToolsUrl = settings.value(QStringLiteral("cmdlineToolsUrl"),
                                       defaultCmdlineToolsUrl()).toString();
    m_theme = settings.value(QStringLiteral("theme"), QString()).toString();
    m_language = settings.value(QStringLiteral("language"), QString()).toString();
    m_miseDeclareOnly = settings.value(QStringLiteral("miseDeclareOnly"), false).toBool();
    m_fontFamily = settings.value(QStringLiteral("fontFamily"), QString()).toString();
    m_toolsSource = m_toolsSourceOverridden ? envToolsSource
                                            : settings.value(QStringLiteral("toolsSource"),
                                                             QStringLiteral("kryu")).toString();
    m_installer = m_installerOverridden ? envInstaller
                                        : settings.value(QStringLiteral("installer")).toString();
    m_cmdlineToolsSource = settings.value(QStringLiteral("cmdlineToolsSource"), QStringLiteral("latest")).toString();
    m_renderer = settings.value(QStringLiteral("renderer")).toString();
    if (!m_renderer.isEmpty() && !renderers().contains(m_renderer))
        m_renderer.clear(); // e.g. a setting copied from another system
    // Before this setting, a Java Home in Settings was the Java Kryu meant.
    m_javaSource = settings.value(QStringLiteral("javaSource"),
                                  m_javaHome.isEmpty() ? QStringLiteral("system") : QStringLiteral("custom")).toString();
    m_channel = qBound(0, settings.value(QStringLiteral("channel"), 0).toInt(), 3);
    const QString accent = settings.value(QStringLiteral("accent")).toString();
    m_accent = QColor::isValidColorName(accent) ? QColor(accent).name() : QString();
    m_screenshotDir = settings.value(QStringLiteral("screenshotDir")).toString();
    m_fileChooser = settings.value(QStringLiteral("fileChooser")).toString() == QLatin1String("kryu")
                        ? QStringLiteral("kryu") : QStringLiteral("system");
    m_mcpHttpEnabled = settings.value(QStringLiteral("mcpHttpEnabled"), false).toBool();
    m_mcpPort = qBound(1024, settings.value(QStringLiteral("mcpPort"), 47821).toInt(), 65535);
    const QString bindAddr = settings.value(QStringLiteral("mcpBindAddress"), QStringLiteral("127.0.0.1")).toString().trimmed();
    m_mcpBindAddress = bindAddr.isEmpty() ? QStringLiteral("127.0.0.1") : bindAddr;
    m_mcpApiKey = settings.value(QStringLiteral("mcpApiKey")).toString();
}

void AppSettings::save()
{
    QSettings settings(kOrg, kApp);
    settings.setValue(QStringLiteral("sdkPath"), m_sdkPath);
    settings.setValue(QStringLiteral("javaHome"), m_javaHome);
    settings.setValue(QStringLiteral("cmdlineToolsUrl"), m_cmdlineToolsUrl);
    settings.setValue(QStringLiteral("theme"), m_theme);
    settings.setValue(QStringLiteral("language"), m_language);
    settings.setValue(QStringLiteral("miseDeclareOnly"), m_miseDeclareOnly);
    settings.setValue(QStringLiteral("fontFamily"), m_fontFamily);
    settings.setValue(QStringLiteral("toolsSource"), m_toolsSource);
    settings.setValue(QStringLiteral("installer"), m_installer);
    settings.setValue(QStringLiteral("javaSource"), m_javaSource);
    settings.setValue(QStringLiteral("cmdlineToolsSource"), m_cmdlineToolsSource);
    settings.setValue(QStringLiteral("renderer"), m_renderer);
    settings.setValue(QStringLiteral("channel"), m_channel);
    settings.setValue(QStringLiteral("fileChooser"), m_fileChooser);
    settings.setValue(QStringLiteral("accent"), m_accent);
    settings.setValue(QStringLiteral("screenshotDir"), m_screenshotDir);
    settings.setValue(QStringLiteral("mcpHttpEnabled"), m_mcpHttpEnabled);
    settings.setValue(QStringLiteral("mcpPort"), m_mcpPort);
    settings.setValue(QStringLiteral("mcpBindAddress"), m_mcpBindAddress);
    settings.setValue(QStringLiteral("mcpApiKey"), m_mcpApiKey);
}

QString AppSettings::screenshotFolder() const
{
    if (!m_screenshotDir.trimmed().isEmpty())
        return m_screenshotDir;
    QString dir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (dir.isEmpty())
        dir = QDir::homePath();
    return QDir::cleanPath(dir + QStringLiteral("/Kryu"));
}

void AppSettings::openScreenshotFolder() const
{
    const QString dir = screenshotFolder();
    QDir().mkpath(dir);
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

void AppSettings::setScreenshotDir(const QString &dir)
{
    if (m_screenshotDir == dir)
        return;
    m_screenshotDir = dir;
    save();
    emit screenshotDirChanged();
}

QString AppSettings::sdkPath() const { return m_sdkPath; }
void AppSettings::setSdkPath(const QString &path)
{
    if (m_sdkPathOverridden || m_sdkPath == path)
        return;
    m_sdkPath = path;
    save();
    emit sdkPathChanged();
}

QString AppSettings::javaHome() const { return m_javaHome; }
void AppSettings::setJavaHome(const QString &path)
{
    if (m_javaHomeOverridden || m_javaHome == path)
        return;
    m_javaHome = path;
    save();
    applyJava();
    emit javaHomeChanged();
}

QString AppSettings::cmdlineToolsUrl() const { return m_cmdlineToolsUrl; }
void AppSettings::setCmdlineToolsUrl(const QString &url)
{
    if (m_cmdlineToolsUrl == url)
        return;
    m_cmdlineToolsUrl = url;
    save();
    emit cmdlineToolsUrlChanged();
}

QString AppSettings::theme() const { return m_theme; }
void AppSettings::setTheme(const QString &theme)
{
    if (m_theme == theme)
        return;
    m_theme = theme;
    save();
    emit themeChanged();
}

void AppSettings::setMiseDeclareOnly(bool on)
{
    if (m_miseDeclareOnly == on)
        return;
    m_miseDeclareOnly = on;
    save();
    emit installerChanged();
}

void AppSettings::setLanguage(const QString &language)
{
    if (m_language == language)
        return;
    m_language = language;
    save();
    emit languageChanged();
}

QString AppSettings::fontFamily() const { return m_fontFamily; }
void AppSettings::setFontFamily(const QString &family)
{
    if (m_fontFamily == family)
        return;
    m_fontFamily = family;
    save();
    emit fontFamilyChanged();
}

QStringList AppSettings::fontFamilies() const
{
    return QFontDatabase::families();
}

QString AppSettings::toLocalPath(const QUrl &url) const
{
    return QDir::cleanPath(url.toLocalFile());
}

QUrl AppSettings::toUrl(const QString &path) const
{
    return QUrl::fromLocalFile(path);
}

QString AppSettings::toolsSource() const { return m_toolsSource; }
void AppSettings::setToolsSource(const QString &source)
{
    if (m_toolsSourceOverridden || m_toolsSource == source)
        return;
    m_toolsSource = source;
    save();
    emit toolsSourceChanged();
}

QString AppSettings::installer() const { return m_installer; }
void AppSettings::setInstaller(const QString &installer)
{
    if (m_installerOverridden || m_installer == installer)
        return;
    m_installer = installer;
    save();
    emit installerChanged();
}

int AppSettings::channel() const { return m_channel; }
void AppSettings::setChannel(int channel)
{
    channel = qBound(0, channel, 3);
    if (m_channel == channel)
        return;
    m_channel = channel;
    save();
    emit channelChanged();
}

void AppSettings::setAccent(const QString &accent)
{
    const QString value = QColor::isValidColorName(accent) ? QColor(accent).name() : QString();
    if (m_accent == value)
        return;
    m_accent = value;
    save();
    emit accentChanged();
}

void AppSettings::setFileChooser(const QString &chooser)
{
    const QString value = chooser == QLatin1String("kryu") ? chooser : QStringLiteral("system");
    if (m_fileChooser == value)
        return;
    m_fileChooser = value;
    save();
    emit fileChooserChanged();
}

void AppSettings::setMcpHttpEnabled(bool enabled)
{
    if (m_mcpHttpEnabled == enabled)
        return;
    m_mcpHttpEnabled = enabled;
    if (enabled && m_mcpApiKey.isEmpty()) {
        QByteArray bytes(24, Qt::Uninitialized);
        QRandomGenerator::system()->generate(bytes.begin(), bytes.end());
        m_mcpApiKey = QStringLiteral("kryu_")
            + QString::fromLatin1(bytes.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
    }
    save();
    emit mcpSettingsChanged();
}

void AppSettings::setMcpPort(int port)
{
    const int clamped = qBound(1024, port, 65535);
    if (m_mcpPort == clamped)
        return;
    m_mcpPort = clamped;
    save();
    emit mcpSettingsChanged();
}

void AppSettings::setMcpBindAddress(const QString &address)
{
    const QString cleaned = address.trimmed().isEmpty() ? QStringLiteral("127.0.0.1") : address.trimmed();
    if (m_mcpBindAddress == cleaned)
        return;
    m_mcpBindAddress = cleaned;
    save();
    emit mcpSettingsChanged();
}

void AppSettings::setMcpApiKey(const QString &key)
{
    if (m_mcpApiKey == key)
        return;
    m_mcpApiKey = key;
    save();
    emit mcpSettingsChanged();
}

QString AppSettings::generateMcpApiKey()
{
    QByteArray bytes(24, Qt::Uninitialized);
    QRandomGenerator::system()->generate(bytes.begin(), bytes.end());
    const QString key = QStringLiteral("kryu_")
        + QString::fromLatin1(bytes.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
    setMcpApiKey(key);
    return key;
}
