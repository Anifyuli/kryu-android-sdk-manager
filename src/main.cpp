#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QPalette>
#include <QQuickStyle>
#include <QLocale>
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
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/kryu.svg")));

    // Material Icons font (see qml/Theme.qml `iconCodes`).
    QFontDatabase::addApplicationFont(
        QStringLiteral(":/fonts/MaterialIcons-Regular.ttf"));

    QQuickStyle::setStyle(QStringLiteral("Basic"));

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

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("Kryu"), QStringLiteral("Main"));

    return QCoreApplication::exec();
}
