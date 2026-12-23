#include <QApplication>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QPalette>
#include <QQuickStyle>
#include <QLocale>
#include <QStyleHints>
#include <QTranslator>

#include "backend/adbmanager.h"
#include "backend/appsettings.h"
#include "backend/avdmanager.h"
#include "backend/commandrunner.h"
#include "backend/envmanager.h"
#include "backend/logmodel.h"
#include "backend/sdkmanager.h"
#include "backend/systeminfo.h"
#include "backend/tooldetector.h"

// Luminance test used when the OS reports an unknown color scheme.
static bool ThemeIsDark(const QPalette &palette)
{
    const QColor c = palette.window().color();
    return 0.2126 * c.redF() + 0.7152 * c.greenF() + 0.0722 * c.blueF() < 0.4;
}

int main(int argc, char *argv[])
{
    // QApplication (not QGuiApplication): desktop platform themes (KDE, GTK)
    // only provide native file dialogs to widget-based applications.
    QApplication app(argc, argv);
    // Internal name: the data folder (user skins) and settings are named
    // after it, so it stays as is; the shown name is "Kryu: SDK Manager for Android".
    QGuiApplication::setApplicationName(QStringLiteral("Kryu Android SDK Manager"));
    QGuiApplication::setApplicationVersion(QStringLiteral(KRYU_VERSION));
    QGuiApplication::setOrganizationName(QStringLiteral("Kryu"));
    // Wayland app-id / X11 class; matches the installed .desktop file.
    QGuiApplication::setDesktopFileName(QStringLiteral("kryu-android-sdk-manager"));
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

    // Follow the system UI language. QLocale::uiLanguages() returns BCP-47
    // tags like "id-ID" while .qm files use underscores ("id_ID"), so
    // normalize before probing :/i18n/kryu_<locale>.qm.
    QTranslator translator;
    QStringList candidates = QLocale::system().uiLanguages();
    candidates.prepend(QLocale::system().name());
    for (QString locale : candidates) {
        locale.replace(QLatin1Char('-'), QLatin1Char('_'));
        if (translator.load(QStringLiteral(":/i18n/kryu_%1.qm").arg(locale))) {
            QCoreApplication::installTranslator(&translator);
            break;
        }
    }

    AppSettings settings;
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
    SdkManager sdkManager(&settings, &runner, &logModel);
    AvdManager avdManager(&settings, &sdkManager, &avdRunner, &logModel);
    EnvManager envManager(&settings, &logModel);
    ToolDetector toolDetector(&settings, &logModel);
    SystemInfo systemInfo(&settings);
    // The engine takes ownership of the image provider.
    auto *adbScreens = new AdbScreenProvider;
    AdbManager adbManager(&settings, &logModel, adbScreens);

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("adbscreen"), adbScreens);
    QQmlContext *context = engine.rootContext();
    context->setContextProperty(QStringLiteral("appSettings"), &settings);
    context->setContextProperty(QStringLiteral("commandRunner"), &runner);
    context->setContextProperty(QStringLiteral("logModel"), &logModel);
    context->setContextProperty(QStringLiteral("sdkManager"), &sdkManager);
    context->setContextProperty(QStringLiteral("avdManager"), &avdManager);
    context->setContextProperty(QStringLiteral("envManager"), &envManager);
    context->setContextProperty(QStringLiteral("toolDetector"), &toolDetector);
    context->setContextProperty(QStringLiteral("systemInfo"), &systemInfo);
    context->setContextProperty(QStringLiteral("adbManager"), &adbManager);

    // System accent color (KDE/GNOME accent, macOS accent, etc.) shown as the
    // palette highlight color. QML reads it via the `systemAccent` context
    // property and feeds it into the Theme singleton.
    // QPalette::Accent (Qt 6.6+) carries the real desktop accent (KDE, GNOME
    // via xdg-desktop-portal, Windows, macOS); Highlight is the fallback.
    {
        const QPalette pal = QGuiApplication::palette();
        QColor accent = pal.color(QPalette::Accent);
        if (!accent.isValid())
            accent = pal.color(QPalette::Highlight);
        context->setContextProperty(QStringLiteral("systemAccent"), accent);
    }

    context->setContextProperty(QStringLiteral("systemDarkMode"), systemDark);

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("Kryu"), QStringLiteral("Main"));

    return QCoreApplication::exec();
}
