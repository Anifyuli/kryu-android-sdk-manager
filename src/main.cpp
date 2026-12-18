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

#include "backend/appsettings.h"
#include "backend/avdmanager.h"
#include "backend/commandrunner.h"
#include "backend/envmanager.h"
#include "backend/logmodel.h"
#include "backend/sdkmanager.h"
#include "backend/tooldetector.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("Kryu Android SDK Manager"));
    QGuiApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QGuiApplication::setOrganizationName(QStringLiteral("Kryu"));
    QGuiApplication::setOrganizationDomain(QStringLiteral("kryu.dev"));
    // Multi-size window icon: small sizes use a simplified variant (the kanji
    // turns to noise below ~48px), larger sizes keep the full artwork. The
    // SVG stays as the scalable fallback.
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
    windowIcon.addFile(QStringLiteral(":/icons/kryu.svg"));
    QGuiApplication::setWindowIcon(windowIcon);

    // Material Icons font (see qml/Theme.qml `iconCodes`).
    QFontDatabase::addApplicationFont(
        QStringLiteral(":/fonts/MaterialIcons-Regular.ttf"));

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    // Dark-mode detection: styleHints.colorScheme first, falling back to the
    // window palette's lightness when the platform reports Unknown.
    const auto scheme = QGuiApplication::styleHints()->colorScheme();
    const bool systemDark = scheme == Qt::ColorScheme::Dark
        || (scheme == Qt::ColorScheme::Unknown
            && QGuiApplication::palette().window().color().lightness() < 128);

    // Apply a matching palette at APPLICATION level so popups, dialogs and
    // other auxiliary windows (which don't inherit the window palette set in
    // QML) also render dark/light correctly. Keep the system accent color.
    {
        QPalette appPalette = systemDark ? QPalette(QPalette::Dark)
                                         : QPalette(QPalette::Light);
        const QColor accent = QGuiApplication::palette().highlight().color();
        appPalette.setColor(QPalette::Highlight, accent);
        appPalette.setColor(QPalette::HighlightedText,
                            accent.lightness() > 140 ? Qt::black : Qt::white);
        QGuiApplication::setPalette(appPalette);
    }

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

    // UI font: empty setting = system default; otherwise the chosen family.
    auto applyUiFont = [&app, &settings]() {
        QFont font = app.font();
        font.setFamily(settings.fontFamily());
        app.setFont(font);
    };
    applyUiFont();
    QObject::connect(&settings, &AppSettings::fontFamilyChanged, &app, applyUiFont);

    CommandRunner runner;
    LogModel logModel;
    SdkManager sdkManager(&settings, &runner, &logModel);
    AvdManager avdManager(&settings, &sdkManager, &runner, &logModel);
    EnvManager envManager(&settings, &logModel);
    ToolDetector toolDetector(&settings, &logModel);

    QQmlApplicationEngine engine;
    QQmlContext *context = engine.rootContext();
    context->setContextProperty(QStringLiteral("appSettings"), &settings);
    context->setContextProperty(QStringLiteral("commandRunner"), &runner);
    context->setContextProperty(QStringLiteral("logModel"), &logModel);
    context->setContextProperty(QStringLiteral("sdkManager"), &sdkManager);
    context->setContextProperty(QStringLiteral("avdManager"), &avdManager);
    context->setContextProperty(QStringLiteral("envManager"), &envManager);
    context->setContextProperty(QStringLiteral("toolDetector"), &toolDetector);

    // System accent color (KDE/GNOME accent, macOS accent, etc.) shown as the
    // palette highlight color. QML reads it via the `systemAccent` context
    // property and feeds it into the Theme singleton.
    context->setContextProperty(QStringLiteral("systemAccent"),
                                QGuiApplication::palette().highlight().color());

    context->setContextProperty(QStringLiteral("systemDarkMode"), systemDark);

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("Kryu"), QStringLiteral("Main"));

    return QCoreApplication::exec();
}
