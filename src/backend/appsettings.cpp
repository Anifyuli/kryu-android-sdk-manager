#include "appsettings.h"

#include <QDir>
#include <QFontDatabase>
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
}

AppSettings::AppSettings(QObject *parent)
    : QObject(parent)
{
    load();
}

void AppSettings::load()
{
    QSettings settings(kOrg, kApp);
    m_sdkPath = settings.value(QStringLiteral("sdkPath"),
                               QDir::homePath() + QStringLiteral("/Android/Sdk")).toString();
    m_javaHome = settings.value(QStringLiteral("javaHome")).toString();
    m_cmdlineToolsUrl = settings.value(QStringLiteral("cmdlineToolsUrl"),
                                       defaultCmdlineToolsUrl()).toString();
    m_theme = settings.value(QStringLiteral("theme"), QString()).toString();
    m_fontFamily = settings.value(QStringLiteral("fontFamily"), QString()).toString();
    m_toolsSource = settings.value(QStringLiteral("toolsSource"),
                                   QStringLiteral("kryu")).toString();
}

void AppSettings::save()
{
    QSettings settings(kOrg, kApp);
    settings.setValue(QStringLiteral("sdkPath"), m_sdkPath);
    settings.setValue(QStringLiteral("javaHome"), m_javaHome);
    settings.setValue(QStringLiteral("cmdlineToolsUrl"), m_cmdlineToolsUrl);
    settings.setValue(QStringLiteral("theme"), m_theme);
    settings.setValue(QStringLiteral("fontFamily"), m_fontFamily);
    settings.setValue(QStringLiteral("toolsSource"), m_toolsSource);
}

QString AppSettings::sdkPath() const { return m_sdkPath; }
void AppSettings::setSdkPath(const QString &path)
{
    if (m_sdkPath == path)
        return;
    m_sdkPath = path;
    save();
    emit sdkPathChanged();
}

QString AppSettings::javaHome() const { return m_javaHome; }
void AppSettings::setJavaHome(const QString &path)
{
    if (m_javaHome == path)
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

QString AppSettings::toolsSource() const { return m_toolsSource; }
void AppSettings::setToolsSource(const QString &source)
{
    if (m_toolsSource == source)
        return;
    m_toolsSource = source;
    save();
    emit toolsSourceChanged();
}
