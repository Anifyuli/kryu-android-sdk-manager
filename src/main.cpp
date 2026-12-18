#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QPalette>
#include <QQuickStyle>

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

    AppSettings settings;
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
