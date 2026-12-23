#pragma once

#include <QObject>
#include <QString>
#include <QUrl>

// Persistent application settings backed by QSettings.
class AppSettings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString sdkPath READ sdkPath WRITE setSdkPath NOTIFY sdkPathChanged)
    Q_PROPERTY(QString javaHome READ javaHome WRITE setJavaHome NOTIFY javaHomeChanged)
    Q_PROPERTY(QString cmdlineToolsUrl READ cmdlineToolsUrl WRITE setCmdlineToolsUrl
                   NOTIFY cmdlineToolsUrlChanged)
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    // UI language: "" = the system's, else a translation code ("es", "zh_CN", …).
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(QString fontFamily READ fontFamily WRITE setFontFamily NOTIFY fontFamilyChanged)
    // "kryu" = tools bundled under sdkPath; "system" = executables on PATH.
    Q_PROPERTY(QString toolsSource READ toolsSource WRITE setToolsSource NOTIFY toolsSourceChanged)
    // Dev-env installer for supporting tools: mise | asdf | sdkman | system ("" = auto).
    Q_PROPERTY(QString installer READ installer WRITE setInstaller NOTIFY installerChanged)
    // mise: only record tools in its global config; `mise install` installs them.
    Q_PROPERTY(bool miseDeclareOnly READ miseDeclareOnly WRITE setMiseDeclareOnly NOTIFY installerChanged)
    // SDK update channel: 0 Stable, 1 Beta, 2 Dev, 3 Canary.
    Q_PROPERTY(int channel READ channel WRITE setChannel NOTIFY channelChanged)
    // File/folder chooser: "system" (native desktop dialog) or "kryu" (built in).
    Q_PROPERTY(QString fileChooser READ fileChooser WRITE setFileChooser NOTIFY fileChooserChanged)
    // Accent color "#rrggbb", or "" for the system's.
    Q_PROPERTY(QString accent READ accent WRITE setAccent NOTIFY accentChanged)
    // Declarative Nix build (KRYU_NIX_MANAGED): tools and environment come
    // from the NixOS/darwin/home-manager configuration, not from Kryu.
    Q_PROPERTY(bool nixManaged READ nixManaged CONSTANT)
    // Environment overrides (KRYU_SDK_PATH, …) from the Nix module: the
    // matching field is pinned and read-only in the UI. Fixed at startup.
    Q_PROPERTY(bool sdkPathOverridden READ sdkPathOverridden CONSTANT)
    Q_PROPERTY(bool javaHomeOverridden READ javaHomeOverridden CONSTANT)
    Q_PROPERTY(bool installerOverridden READ installerOverridden CONSTANT)
    Q_PROPERTY(bool toolsSourceOverridden READ toolsSourceOverridden CONSTANT)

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
    QString language() const { return m_language; }
    void setLanguage(const QString &language);

    // Font family for the UI — empty means the system default font.
    QString fontFamily() const;
    void setFontFamily(const QString &family);

    Q_INVOKABLE QStringList fontFamilies() const;
    // FolderDialog returns URLs; this gives a proper local path on every OS.
    Q_INVOKABLE QString toLocalPath(const QUrl &url) const;
    Q_INVOKABLE QUrl toUrl(const QString &path) const;

    QString toolsSource() const;
    void setToolsSource(const QString &source);

    QString installer() const;
    void setInstaller(const QString &installer);
    bool miseDeclareOnly() const { return m_miseDeclareOnly; }
    void setMiseDeclareOnly(bool on);

    int channel() const;
    void setChannel(int channel);

    QString fileChooser() const { return m_fileChooser; }
    void setFileChooser(const QString &chooser);
    QString accent() const { return m_accent; }
    void setAccent(const QString &accent);

    bool nixManaged() const
    {
#ifdef KRYU_NIX_MANAGED
        return true;
#else
        return false;
#endif
    }
    bool sdkPathOverridden() const { return m_sdkPathOverridden; }
    bool javaHomeOverridden() const { return m_javaHomeOverridden; }
    bool installerOverridden() const { return m_installerOverridden; }
    bool toolsSourceOverridden() const { return m_toolsSourceOverridden; }

signals:
    void sdkPathChanged();
    void javaHomeChanged();
    void cmdlineToolsUrlChanged();
    void themeChanged();
    void languageChanged();
    void fontFamilyChanged();
    void toolsSourceChanged();
    void installerChanged();
    void channelChanged();
    void fileChooserChanged();
    void accentChanged();

private:
    void load();
    void save();

    QString m_sdkPath;
    QString m_javaHome;
    QString m_cmdlineToolsUrl;
    QString m_theme;
    QString m_language;
    bool m_miseDeclareOnly = false;
    QString m_fontFamily;
    QString m_toolsSource;
    QString m_installer;
    int m_channel = 0;
    QString m_fileChooser = QStringLiteral("system");
    QString m_accent;
    bool m_sdkPathOverridden = false;
    bool m_javaHomeOverridden = false;
    bool m_installerOverridden = false;
    bool m_toolsSourceOverridden = false;
};
