#pragma once

#include <QObject>
#include <QString>

// Persistent application settings backed by QSettings.
class AppSettings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString sdkPath READ sdkPath WRITE setSdkPath NOTIFY sdkPathChanged)
    Q_PROPERTY(QString javaHome READ javaHome WRITE setJavaHome NOTIFY javaHomeChanged)
    Q_PROPERTY(QString cmdlineToolsUrl READ cmdlineToolsUrl WRITE setCmdlineToolsUrl
                   NOTIFY cmdlineToolsUrlChanged)
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(QString fontFamily READ fontFamily WRITE setFontFamily NOTIFY fontFamilyChanged)
    // "kryu" = tools bundled under sdkPath; "system" = executables on PATH.
    Q_PROPERTY(QString toolsSource READ toolsSource WRITE setToolsSource NOTIFY toolsSourceChanged)

public:
    explicit AppSettings(QObject *parent = nullptr);

    QString sdkPath() const;
    void setSdkPath(const QString &path);

    QString javaHome() const;
    void setJavaHome(const QString &path);

    QString cmdlineToolsUrl() const;
    void setCmdlineToolsUrl(const QString &url);

    // "", "light" or "dark" — empty means follow the system.
    QString theme() const;
    void setTheme(const QString &theme);

    // Font family for the UI — empty means the system default font.
    QString fontFamily() const;
    void setFontFamily(const QString &family);

    Q_INVOKABLE QStringList fontFamilies() const;

    QString toolsSource() const;
    void setToolsSource(const QString &source);

signals:
    void sdkPathChanged();
    void javaHomeChanged();
    void cmdlineToolsUrlChanged();
    void themeChanged();
    void fontFamilyChanged();
    void toolsSourceChanged();

private:
    void load();
    void save();

    QString m_sdkPath;
    QString m_javaHome;
    QString m_cmdlineToolsUrl;
    QString m_theme;
    QString m_fontFamily;
    QString m_toolsSource;
};
