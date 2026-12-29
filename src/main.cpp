#include <QCryptographicHash>
#include <QLocalServer>
#include <QLocalSocket>
#include <QSettings>
#include <QApplication>
#include <QPointer>
#include <cstdio>
#include <functional>
#include <QEvent>
#include <QCommandLineParser>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QQmlApplicationEngine>
#include <QQmlNetworkAccessManagerFactory>
#include <QQmlContext>
#include <QPalette>
#include <QQuickStyle>
#include <QLocale>
#include <QStandardPaths>
#include <QStyleHints>
#include <QTranslator>

#include "backend/adbmanager.h"
#include "backend/appsettings.h"
#include "backend/avdmanager.h"
#include "backend/commandrunner.h"
#include "backend/envmanager.h"
#include "backend/logmodel.h"
#include "backend/mcpserver.h"
#include "backend/sdkmanager.h"
#include "backend/systeminfo.h"
#include "backend/tooldetector.h"
#include "tray.h"
#include "updater.h"
#include "backend/javaruntime.h"
#include "backend/qrpairing.h"
#include "backend/logcatmodel.h"

#include <QtGui/qtguiglobal.h>

namespace {
// Network for QML (the map tiles in Extended controls): a User-Agent that
// names Kryu and a disk cache, as OpenStreetMap's tile usage policy asks.
// create() runs on QML loader threads: each call makes its own manager.
class KryuNetworkManager : public QNetworkAccessManager
{
public:
    using QNetworkAccessManager::QNetworkAccessManager;
protected:
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &original, QIODevice *data) override
    {
        QNetworkRequest req(original);
        req.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("Kryu/" KRYU_VERSION " (+https://github.com/Anifyuli/kryu-android-sdk-manager)"));
        req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
        return QNetworkAccessManager::createRequest(op, req, data);
    }
};
class KryuNetworkFactory : public QQmlNetworkAccessManagerFactory
{
public:
    QNetworkAccessManager *create(QObject *parent) override
    {
        auto *nam = new KryuNetworkManager(parent);
        auto *cache = new QNetworkDiskCache(nam);
        cache->setCacheDirectory(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/network"));
        cache->setMaximumCacheSize(200 * 1024 * 1024);
        nam->setCache(cache);
        return nam;
    }
};
} // namespace
#if QT_CONFIG(opengl) // not in Qt for Windows on Arm
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#endif
#include <QQuickWindow>
// QRhi names the device on every backend (D3D, Metal, Vulkan, GL); its
// headers ship with the Qt installer but not always with distro Qt.
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0) && __has_include(<rhi/qrhi.h>)
#include <rhi/qrhi.h>
#define KRYU_HAVE_RHI
#endif

// Luminance test used when the OS reports an unknown color scheme.
static bool ThemeIsDark(const QPalette &palette)
{
    const QColor c = palette.window().color();
    return 0.2126 * c.redF() + 0.7152 * c.greenF() + 0.0722 * c.blueF() < 0.4;
}

namespace {
// Calls back when the application palette changes (desktop accent or color
// scheme switched while Kryu runs).
class PaletteWatcher : public QObject
{
public:
    explicit PaletteWatcher(std::function<void()> onChange) : m_onChange(std::move(onChange)) {}
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == qApp && event->type() == QEvent::ApplicationPaletteChange)
            m_onChange();
        return false;
    }

private:
    std::function<void()> m_onChange;
};
} // namespace

int main(int argc, char *argv[])
{
    // --verbose: Qt/QML messages go to the terminal even when stderr is not
    // one (e.g. a journal); read before Qt starts logging.
    bool verbose = false;
    for (int i = 1; i < argc; ++i)
        verbose |= qstrcmp(argv[i], "-v") == 0 || qstrcmp(argv[i], "--verbose") == 0;
    if (verbose)
        qputenv("QT_FORCE_STDERR_LOGGING", "1");

    // QApplication (not QGuiApplication): desktop platform themes (KDE, GTK)
    // only provide native file dialogs to widget-based applications.
    QApplication app(argc, argv);
    // Internal name: the data folder (user skins) and settings are named
    // after it, so it stays as is; the shown name is "Kryu: SDK Manager for Android".
    QGuiApplication::setApplicationName(QStringLiteral("Kryu Android SDK Manager"));
    QGuiApplication::setApplicationVersion(QStringLiteral(KRYU_VERSION));
    QGuiApplication::setOrganizationName(QStringLiteral("Kryu"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral(
        "Kryu: SDK Manager for Android.\nFor the command line, see 'kryu --help'."));
    parser.addHelpOption();
    // Qt's addVersionOption() takes -v, which is --verbose here.
    const QCommandLineOption versionOpt({QStringLiteral("V"), QStringLiteral("version")},
                                        QStringLiteral("Show the version."));
    parser.addOption(versionOpt);
    parser.addOption({{QStringLiteral("v"), QStringLiteral("verbose")},
                      QStringLiteral("Print Kryu's activity log and Qt/QML messages to the terminal.")});
    parser.process(app);
    if (parser.isSet(versionOpt))
        parser.showVersion();

    // One Kryu per user (and settings file): starting it again brings the
    // running one forward, so two never mirror the same device.
    const QString instanceName = QStringLiteral("kryu-")
        + QString::fromLatin1(QCryptographicHash::hash(QSettings().fileName().toUtf8(), QCryptographicHash::Sha1).toHex().left(16));
    {
        QLocalSocket running;
        running.connectToServer(instanceName);
        if (running.waitForConnected(1000)) {
            running.write("show\n");
            running.waitForBytesWritten(1000);
            return 0;
        }
    }
    QLocalServer instanceServer;
    instanceServer.setSocketOptions(QLocalServer::UserAccessOption);
    QLocalServer::removeServer(instanceName); // left behind by a crash
    instanceServer.listen(instanceName);
    // Wayland app-id / X11 class; matches the installed .desktop file. Only
    // when it is installed: Qt registers the name with xdg-desktop-portal,
    // which warns for an unknown app (e.g. running from the build tree).
    // The Flatpak installs it under the AppStream id, packages under the
    // executable name (which is also the app-id without one).
    const QString desktopId = QStringLiteral("io.github.anifyuli.kryu_android_sdk_manager");
    const QString legacyDesktopId = QStringLiteral("kryu-android-sdk-manager");
    if (!QStandardPaths::locate(QStandardPaths::ApplicationsLocation, desktopId + QStringLiteral(".desktop")).isEmpty())
        QGuiApplication::setDesktopFileName(desktopId);
    else if (!QStandardPaths::locate(QStandardPaths::ApplicationsLocation, legacyDesktopId + QStringLiteral(".desktop")).isEmpty())
        QGuiApplication::setDesktopFileName(legacyDesktopId);
    QGuiApplication::setOrganizationDomain(QStringLiteral("kryu.dev"));
    // Multi-size window icon from the launcher artwork.
    QIcon windowIcon;
    windowIcon.addFile(QStringLiteral(":/icons/png/kryu-16.png"), QSize(16, 16));
    windowIcon.addFile(QStringLiteral(":/icons/png/kryu-22.png"), QSize(22, 22));
    windowIcon.addFile(QStringLiteral(":/icons/png/kryu-24.png"), QSize(24, 24));
    windowIcon.addFile(QStringLiteral(":/icons/png/kryu-32.png"), QSize(32, 32));
    windowIcon.addFile(QStringLiteral(":/icons/png/kryu-48.png"), QSize(48, 48));
    windowIcon.addFile(QStringLiteral(":/icons/png/kryu-64.png"), QSize(64, 64));
    windowIcon.addFile(QStringLiteral(":/icons/png/kryu-128.png"), QSize(128, 128));
    windowIcon.addFile(QStringLiteral(":/icons/png/kryu-256.png"), QSize(256, 256));
    windowIcon.addFile(QStringLiteral(":/icons/png/kryu-512.png"), QSize(512, 512));
    QGuiApplication::setWindowIcon(windowIcon);

    // Material Icons font (see qml/Theme.qml `iconCodes`).
    QFontDatabase::addApplicationFont(
        QStringLiteral(":/fonts/MaterialIcons-Regular.ttf"));
    QFontDatabase::addApplicationFont( // outline set, for the device's keys
        QStringLiteral(":/fonts/MaterialIconsOutlined-Regular.otf"));

    // Material style makes native popups/dialogs follow the window palette in
    // dark mode instead of forcing light text on dark surfaces.
    QQuickStyle::setStyle(QStringLiteral("Material"));
    // Dense variant: ComboBox/Switch sized like our 40px buttons and fields.
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_MATERIAL_VARIANT"))
        qputenv("QT_QUICK_CONTROLS_MATERIAL_VARIANT", "Dense");

    // Dark-mode detection: styleHints.colorScheme first, falling back to the
    // window palette's lightness when the platform reports Unknown.
    const auto scheme = QGuiApplication::styleHints()->colorScheme();
    const bool systemDark = scheme == Qt::ColorScheme::Dark
        || (scheme == Qt::ColorScheme::Unknown
            && ThemeIsDark(QGuiApplication::palette()));

    // Dark/light for controls and popups is driven from QML via the Material
    // attached properties (Main.qml), so no application palette override.

    AppSettings settings;
    // Settings › Rendering: the graphics API, before the first window exists.
    // QSG_RHI_BACKEND (or QT_QUICK_BACKEND) still wins, for trying one out.
    if (qEnvironmentVariableIsEmpty("QSG_RHI_BACKEND") && qEnvironmentVariableIsEmpty("QT_QUICK_BACKEND")) {
        static const QHash<QString, QSGRendererInterface::GraphicsApi> apis = {
            {QStringLiteral("d3d11"), QSGRendererInterface::Direct3D11},
            {QStringLiteral("d3d12"), QSGRendererInterface::Direct3D12},
            {QStringLiteral("metal"), QSGRendererInterface::Metal},
            {QStringLiteral("opengl"), QSGRendererInterface::OpenGL},
            {QStringLiteral("vulkan"), QSGRendererInterface::Vulkan},
            {QStringLiteral("software"), QSGRendererInterface::Software}};
        if (apis.contains(settings.renderer()))
            QQuickWindow::setGraphicsApi(apis.value(settings.renderer()));
    }
    // UI language: the one picked in Settings, else the system's (QTranslator
    // tries each system UI language, then its language alone: pt_PT -> pt).
    // "en" is the source text. Changing it retranslates the running UI.
    QTranslator translator;
    auto loadLanguage = [&translator, &settings] {
        QCoreApplication::removeTranslator(&translator);
        const QString lang = settings.language();
        if (lang == QLatin1String("en"))
            return;
        const QLocale locale = lang.isEmpty() ? QLocale::system() : QLocale(lang);
        if (translator.load(locale, QStringLiteral("kryu"), QStringLiteral("_"), QStringLiteral(":/i18n")))
            QCoreApplication::installTranslator(&translator);
    };
    loadLanguage();
    // Default Material theme for every window, including Qt's own dialogs
    // that open in separate windows and don't inherit Main.qml's
    // Material.theme (their icons were black on dark). Applies at startup.
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_MATERIAL_THEME")) {
        const QString t = settings.theme();
        const bool dark = t == QLatin1String("dark") || (t.isEmpty() && systemDark);
        qputenv("QT_QUICK_CONTROLS_MATERIAL_THEME", dark ? "Dark" : "Light");
    }

    // UI font: empty setting = system default; otherwise the chosen family.
    // Empty family must restore the platform default, not setFamily("")
    // (which resolves to an arbitrary fallback, often monospace).
    const QFont defaultFont = QGuiApplication::font();
    auto applyUiFont = [&app, &settings, defaultFont]() {
        QFont font = defaultFont;
        if (!settings.fontFamily().isEmpty())
            font.setFamily(settings.fontFamily());
        app.setFont(font);
    };
    applyUiFont();
    QObject::connect(&settings, &AppSettings::fontFamilyChanged, &app, applyUiFont);

    // Separate runners: sharing one made each manager see the other's
    // commandFinished and stall its own queue.
    CommandRunner runner;
    CommandRunner avdRunner;
    LogModel logModel;
    LogFilterModel logFilter; // the Logs page's filtered view
    logFilter.setSourceModel(&logModel);
    if (verbose) {
        // Everything the Logs page shows, as it happens.
        QObject::connect(&logModel, &QAbstractItemModel::rowsInserted, &app,
                         [&logModel](const QModelIndex &, int first, int last) {
            static const char *levels[] = {"DEBUG", "INFO", "WARN", "ERROR"};
            for (int row = first; row <= last; ++row) {
                const QModelIndex i = logModel.index(row);
                if (logModel.data(i, LogModel::SourceRole).toString() == QLatin1String("app"))
                    continue; // Qt already printed it
                const int level = qBound(0, logModel.data(i, LogModel::LevelRole).toInt(), 3);
                fprintf(stderr, "[%s] %-5s %s\n",
                        qPrintable(logModel.data(i, LogModel::TimeRole).toString()), levels[level],
                        qPrintable(logModel.data(i, LogModel::MessageRole).toString()));
            }
            fflush(stderr);
        });
    }
    // Qt and QML warnings go to the Logs page too (source "app"), from any
    // thread, and still to the terminal.
    static QPointer<LogModel> qtLog = &logModel;
    static QtMessageHandler previousHandler = qInstallMessageHandler(
        [](QtMsgType type, const QMessageLogContext &ctx, const QString &msg) {
            // Qt returns null for its own default handler: print as it would.
            if (previousHandler)
                previousHandler(type, ctx, msg);
            else
                fprintf(stderr, "%s\n", qPrintable(qFormatLogMessage(type, ctx, msg)));
            if (type == QtDebugMsg || !qtLog)
                return;
            const int level = type == QtInfoMsg ? LogModel::DebugLevel
                            : type == QtWarningMsg ? LogModel::WarningLevel : LogModel::ErrorLevel;
            QMetaObject::invokeMethod(qtLog, [level, msg] {
                if (qtLog)
                    qtLog->add(level, msg, QStringLiteral("app"));
            }, Qt::QueuedConnection);
        });
    SdkManager sdkManager(&settings, &runner, &logModel);
    AvdManager avdManager(&settings, &sdkManager, &avdRunner, &logModel);
    EnvManager envManager(&settings, &logModel);
    JavaRuntime javaRuntime(&settings, &logModel); // Kryu's own Java (JBR) for the SDK tools
    ToolDetector toolDetector(&settings, &logModel);
    SystemInfo systemInfo(&settings);
    // The engine takes ownership of the image provider.
    auto *adbScreens = new AdbScreenProvider;
    AdbManager adbManager(&settings, &logModel, adbScreens);
    QrPairing qrPairing(&adbManager, &logModel);
    LogcatModel logcatModel(&adbManager);
    McpServer mcpServer(&settings, &logModel, &sdkManager, &avdManager, &adbManager, &envManager, &systemInfo);
    mcpServer.syncFromSettings();
    Updater updater; // before the engine: QML bindings outlive it otherwise

    KryuNetworkFactory networkFactory; // before the engine, so it outlives it
    QQmlApplicationEngine engine;
    engine.setNetworkAccessManagerFactory(&networkFactory);
    engine.addImageProvider(QStringLiteral("adbscreen"), adbScreens);
    QQmlContext *context = engine.rootContext();
    context->setContextProperty(QStringLiteral("appSettings"), &settings);
    context->setContextProperty(QStringLiteral("commandRunner"), &runner);
    context->setContextProperty(QStringLiteral("logModel"), &logModel);
    context->setContextProperty(QStringLiteral("logFilter"), &logFilter);
    context->setContextProperty(QStringLiteral("sdkManager"), &sdkManager);
    context->setContextProperty(QStringLiteral("avdManager"), &avdManager);
    context->setContextProperty(QStringLiteral("envManager"), &envManager);
    context->setContextProperty(QStringLiteral("toolDetector"), &toolDetector);
    context->setContextProperty(QStringLiteral("systemInfo"), &systemInfo);
    context->setContextProperty(QStringLiteral("adbManager"), &adbManager);
    context->setContextProperty(QStringLiteral("qrPairing"), &qrPairing);
    context->setContextProperty(QStringLiteral("logcatModel"), &logcatModel);
    Tray tray; // shown while Kryu downloads, also with its window closed
    context->setContextProperty(QStringLiteral("tray"), &tray);
    context->setContextProperty(QStringLiteral("mcpServer"), &mcpServer);
    context->setContextProperty(QStringLiteral("updater"), &updater);
    context->setContextProperty(QStringLiteral("javaRuntime"), &javaRuntime);

    // System accent color (KDE/GNOME accent, macOS accent, etc.) shown as the
    // palette highlight color. QML reads it via the `systemAccent` context
    // property and feeds it into the Theme singleton.
    // QPalette::Accent (Qt 6.6+) carries the real desktop accent (KDE, GNOME
    // via xdg-desktop-portal, Windows, macOS); Highlight is the fallback.
    const auto readSystemAccent = [context] {
        const QPalette pal = QGuiApplication::palette();
        QColor accent = pal.color(QPalette::Accent);
        if (!accent.isValid())
            accent = pal.color(QPalette::Highlight);
        context->setContextProperty(QStringLiteral("systemAccent"), accent);
    };
    readSystemAccent();

    context->setContextProperty(QStringLiteral("systemDarkMode"), systemDark);

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);

    // The module is compiled in under qrc:/Kryu (RESOURCE_PREFIX /), which
    // is not a default import path. Without this, an installed binary finds
    // no Kryu/qmldir (a build-tree one only works because Kryu/ sits next to
    // the executable).
    engine.addImportPath(QStringLiteral("qrc:/"));
    engine.loadFromModule(QStringLiteral("Kryu"), QStringLiteral("Main"));
    QObject::connect(&instanceServer, &QLocalServer::newConnection, &engine, [&engine, &instanceServer] {
        delete instanceServer.nextPendingConnection();
        if (auto *w = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0))) {
            w->setWindowStates(w->windowStates() & ~Qt::WindowMinimized);
            w->show();
            w->raise();
            w->requestActivate();
        }
    });

    // Changing the desktop accent while Kryu runs recolors it too.
    PaletteWatcher paletteWatcher([&engine, readSystemAccent] {
        readSystemAccent();
        if (QObject *root = engine.rootObjects().value(0))
            QMetaObject::invokeMethod(root, "applyTheme");
    });
    app.installEventFilter(&paletteWatcher);
    QObject::connect(&settings, &AppSettings::languageChanged, &engine,
                     [&engine, loadLanguage, &toolDetector, &envManager, &systemInfo] {
        loadLanguage();
        engine.retranslate();
        // Texts the backend built in the old language.
        toolDetector.refresh();
        envManager.refresh();
        systemInfo.refresh();
    });

    // The Dashboard names the GPU Kryu actually renders on, so a launch on
    // the dGPU (Windows GPU preference, prime-run, DRI_PRIME) shows the dGPU.
    if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0))) {
        QObject::connect(window, &QQuickWindow::sceneGraphInitialized, &systemInfo, [window, &systemInfo] {
            QString name;
#ifdef KRYU_HAVE_RHI
            if (QRhi *rhi = window->rhi())
                name = QString::fromUtf8(rhi->driverInfo().deviceName);
#endif
#if QT_CONFIG(opengl)
            if (name.isEmpty())
                if (QOpenGLContext *gl = QOpenGLContext::currentContext())
                    name = QString::fromLatin1(reinterpret_cast<const char *>(
                        gl->functions()->glGetString(GL_RENDERER)));
#endif
            if (!name.isEmpty())
                QMetaObject::invokeMethod(&systemInfo, [&systemInfo, name] { systemInfo.setRenderGpu(name); });
        }, Qt::DirectConnection); // render thread: read there, hand over queued
    }

    return QCoreApplication::exec();
}
