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
    // Which command-line tools Kryu downloads: "latest" (Google's
    // cmdline-tools;latest, as Android Studio installs; its sdkmanager is the
    // Android CLI) or "url" (cmdlineToolsUrl).
    Q_PROPERTY(QString cmdlineToolsSource READ cmdlineToolsSource WRITE setCmdlineToolsSource
                   NOTIFY cmdlineToolsUrlChanged)
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    // UI language: "" = the system's, else a translation code ("es", "zh_CN", …).
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(QString fontFamily READ fontFamily WRITE setFontFamily NOTIFY fontFamilyChanged)
    // "kryu" = tools bundled under sdkPath; "system" = executables on PATH.
    Q_PROPERTY(QString toolsSource READ toolsSource WRITE setToolsSource NOTIFY toolsSourceChanged)
    // Java for the SDK tools (sdkmanager, avdmanager): "kryu" (Kryu's own
    // JBR, like Android Studio), "system" (JAVA_HOME / PATH / a JDK found in
    // the usual places) or "custom" (Java Home below).
    Q_PROPERTY(QString javaSource READ javaSource WRITE setJavaSource NOTIFY javaChanged)
    // The Java home the SDK tools get now ("" = none found).
    Q_PROPERTY(QString toolsJava READ toolsJava NOTIFY javaChanged)
    // Graphics API for Kryu's windows: "" (Qt's choice), or one of
    // renderers(); read at start (Qt picks it before the first window).
    Q_PROPERTY(QString renderer READ renderer WRITE setRenderer NOTIFY rendererChanged)
    // The one this run uses (a change waits for the next start).
    Q_PROPERTY(QString startRenderer READ startRenderer CONSTANT)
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
    // Where screenshots go; "" means screenshotFolder()'s default, Pictures/Kryu.
    Q_PROPERTY(QString screenshotDir READ screenshotDir WRITE setScreenshotDir NOTIFY screenshotDirChanged)
    // MCP server settings: stdio is always available via `kryu mcp`; HTTP can be
    // enabled from Settings. Optional API key protects access when non-empty.
    Q_PROPERTY(bool mcpHttpEnabled READ mcpHttpEnabled WRITE setMcpHttpEnabled NOTIFY mcpSettingsChanged)
    Q_PROPERTY(int mcpPort READ mcpPort WRITE setMcpPort NOTIFY mcpSettingsChanged)
    Q_PROPERTY(QString mcpBindAddress READ mcpBindAddress WRITE setMcpBindAddress NOTIFY mcpSettingsChanged)
    Q_PROPERTY(QString mcpApiKey READ mcpApiKey WRITE setMcpApiKey NOTIFY mcpSettingsChanged)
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
    QString cmdlineToolsSource() const { return m_cmdlineToolsSource; }
    void setCmdlineToolsSource(const QString &source);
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
    QString javaSource() const { return m_javaSource; }
    void setJavaSource(const QString &source);
    QString toolsJava() const { return m_toolsJava; }
    QString renderer() const { return m_renderer; }
    QString startRenderer() const { return m_startRenderer; }
    void setRenderer(const QString &renderer);
    // The graphics APIs this build can use here, e.g. {"d3d11", "d3d12", "software"}.
    Q_INVOKABLE QStringList renderers() const;
    // Puts the chosen Java in Kryu's environment (JAVA_HOME, PATH), which
    // every SDK tool Kryu starts inherits. Called again when it changes.
    void applyJava();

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
    QString screenshotDir() const { return m_screenshotDir; }
    Q_INVOKABLE QString screenshotFolder() const;
    Q_INVOKABLE void openScreenshotFolder() const; // creates it first
    void setScreenshotDir(const QString &dir);

    bool mcpHttpEnabled() const { return m_mcpHttpEnabled; }
    void setMcpHttpEnabled(bool enabled);
    int mcpPort() const { return m_mcpPort; }
    void setMcpPort(int port);
    QString mcpBindAddress() const { return m_mcpBindAddress; }
    void setMcpBindAddress(const QString &address);
    QString mcpApiKey() const { return m_mcpApiKey; }
    void setMcpApiKey(const QString &key);
    Q_INVOKABLE QString generateMcpApiKey();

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
    void javaChanged();
    void rendererChanged();
    void installerChanged();
    void channelChanged();
    void fileChooserChanged();
    void accentChanged();
    void screenshotDirChanged();
    void mcpSettingsChanged();

private:
    void load();
    void save();

    QString m_sdkPath;
    QString m_javaHome;
    QString m_cmdlineToolsUrl;
    QString m_cmdlineToolsSource;
    QString m_theme;
    QString m_language;
    bool m_miseDeclareOnly = false;
    QString m_fontFamily;
    QString m_toolsSource;
    QString m_installer;
    QString m_javaSource;
    QString m_renderer;
    QString m_startRenderer;
    QString m_toolsJava;
    QString m_screenshotDir;
    int m_channel = 0;
    QString m_fileChooser = QStringLiteral("system");
    QString m_accent;
    bool m_mcpHttpEnabled = false;
    int m_mcpPort = 47821;
    QString m_mcpBindAddress = QStringLiteral("127.0.0.1");
    QString m_mcpApiKey;
    bool m_sdkPathOverridden = false;
    bool m_javaHomeOverridden = false;
    bool m_installerOverridden = false;
    bool m_toolsSourceOverridden = false;
};
