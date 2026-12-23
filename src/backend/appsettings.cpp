#include "appsettings.h"

#include <QColor>

#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QProcessEnvironment>
#include <QSettings>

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
    m_channel = qBound(0, settings.value(QStringLiteral("channel"), 0).toInt(), 3);
    const QString accent = settings.value(QStringLiteral("accent")).toString();
    m_accent = QColor::isValidColorName(accent) ? QColor(accent).name() : QString();
    m_fileChooser = settings.value(QStringLiteral("fileChooser")).toString() == QLatin1String("kryu")
                        ? QStringLiteral("kryu") : QStringLiteral("system");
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
    settings.setValue(QStringLiteral("channel"), m_channel);
    settings.setValue(QStringLiteral("fileChooser"), m_fileChooser);
    settings.setValue(QStringLiteral("accent"), m_accent);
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
