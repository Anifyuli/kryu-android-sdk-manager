// kryu: command-line front end to the same backends the app uses.
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QEventLoop>
#include <QFileInfo>
#include <QJsonDocument>
#include <QProcess>
#include <QRegularExpression>
#include <QSysInfo>
#include <QTextStream>
#include <QTimer>

#include <cstdio>
#ifdef Q_OS_WIN
#include <io.h>
#define isatty _isatty
#define fileno _fileno
#else
#include <unistd.h>
#endif

#include "backend/adbmanager.h"
#include "backend/appsettings.h"
#include "backend/javaruntime.h"
#include "backend/avdmanager.h"
#include "backend/commandrunner.h"
#include "backend/envmanager.h"
#include "backend/logmodel.h"
#include "backend/mcpserver.h"
#include "backend/sdkmanager.h"
#include "backend/systeminfo.h"

static QTextStream out(stdout);
static QTextStream err(stderr);

static const char *kUsage = R"(Commands:
  sdk list [--available | --updates]   installed packages (or the others)
  sdk install <package>...             install packages, e.g. platforms/android-36
  sdk uninstall <package>...
  sdk update                           update every installed package
  sdk licenses                         accept the SDK licenses
  sdk setup                            download the command-line tools
  sdk starter [--yes] [--no-emulator]  set up what an Android app needs, with
                                       a first emulator (start here)
  avd list                             virtual devices and whether they run
  avd images                           system images (installed and downloadable)
  avd profiles                         hardware profiles for --device
  avd create <name> --image <path> [--device <id>]
  avd start <name> [--headless]        --headless: no emulator window
  avd stop <name>
  avd delete <name>
  devices [list]                       connected phones and emulators
  devices connect <host:port>
  devices pair <host:port> <code>
  devices disconnect <serial>
  devices install <apk> [-s serial]
  devices screenshot [-s serial]       to the Settings folder (Pictures/Kryu)
  devices reboot [recovery | bootloader] [-s serial]
  java                                 the Java the SDK tools use, and from where
  java install                         download or update Kryu's own Java (JBR)
  java use <kryu | system | custom>    kryu: Kryu's JBR, like Android Studio;
                                       system: JAVA_HOME / PATH / a found JDK;
                                       custom: Java Home from the app's Settings
  mcp [--http] [--host addr] [--port n] [--key secret]
                                       run MCP server (stdio by default)

Installing accepts the SDK licenses, as the app does. Settings (SDK path,
tools source) are shared with the Kryu app.)";

struct Cli {
    AppSettings settings;
    CommandRunner runner;
    CommandRunner avdRunner;
    LogModel log;
    SdkManager sdk{&settings, &runner, &log};
    AvdManager avd{&settings, &sdk, &avdRunner, &log};
    AdbManager adb{&settings, &log, nullptr};
    JavaRuntime java{&settings, &log};
    int errors = 0;
    bool json = false;

    bool idle()
    {
        return !sdk.busy() && sdk.downloadProgress() < 0 && !avd.busy() && !java.busy()
            && adb.findChildren<QProcess *>().isEmpty()
            && (avd.pendingCreate().isEmpty() || errors > 0);
    }

    // The backends are asynchronous and queue follow-up steps, so wait until
    // nothing has run for half a second.
    void wait()
    {
        QEventLoop loop;
        QTimer tick;
        int calm = 0;
        tick.callOnTimeout([&] {
            calm = idle() ? calm + 1 : 0;
            if (calm >= 5)
                loop.quit();
        });
        tick.start(100);
        loop.exec();
    }

    void table(const QVariantList &rows, const QStringList &cols)
    {
        if (json) {
            out << QJsonDocument::fromVariant(rows).toJson();
            return;
        }
        if (rows.isEmpty()) {
            err << "(none)\n";
            return;
        }
        QList<int> width;
        for (const QString &c : cols)
            width << c.size();
        for (const QVariant &r : rows)
            for (int i = 0; i < cols.size(); ++i)
                width[i] = qMax(width[i], r.toMap().value(cols[i]).toString().size());
        auto line = [&](const QStringList &cells) {
            QString s;
            for (int i = 0; i < cells.size(); ++i)
                s += i + 1 < cells.size() ? cells[i].leftJustified(width[i] + 2) : cells[i];
            out << s << '\n';
        };
        QStringList head;
        for (const QString &c : cols)
            head << c.toUpper();
        line(head);
        for (const QVariant &r : rows) {
            QStringList cells;
            for (const QString &c : cols)
                cells << r.toMap().value(c).toString();
            line(cells);
        }
    }

    QVariantList devices()
    {
        adb.refresh();
        wait();
        return adb.devices();
    }

    // -s, or the only device that is online.
    QString serial(const QString &given)
    {
        if (!given.isEmpty())
            return given;
        QStringList online;
        for (const QVariant &d : devices())
            if (d.toMap().value(QStringLiteral("state")) == QLatin1String("device"))
                online << d.toMap().value(QStringLiteral("serial")).toString();
        if (online.size() == 1)
            return online.first();
        err << (online.isEmpty() ? "No device is connected.\n"
                                 : "Several devices are connected: pick one with -s.\n");
        return {};
    }

    QString runningSerial(const QString &avdName)
    {
        for (const QVariant &d : devices())
            if (d.toMap().value(QStringLiteral("avdName")) == avdName)
                return d.toMap().value(QStringLiteral("serial")).toString();
        return {};
    }
};

// Starter Pack, as in the app: newest Google Play image for this CPU, the
// platform of the same API (else the newest), newest stable Build-Tools.
static int starter(Cli &cli, bool yes, bool emulator)
{
    if (!cli.sdk.cmdlineToolsInstalled()) {
        err << "Downloading the Android command-line tools first (the installer for the rest).\n";
        cli.sdk.installCmdlineTools();
        cli.wait();
        if (!cli.sdk.cmdlineToolsInstalled())
            return 1;
    }
    cli.sdk.refresh();
    cli.avd.refresh(); // hardware profiles
    cli.wait();
    cli.avd.scanAvds();

    QStringList installed, all;
    for (const QVariant &v : cli.sdk.installed())
        installed << v.toMap().value(QStringLiteral("path")).toString();
    all = installed;
    for (const QVariant &v : cli.sdk.available())
        all << v.toMap().value(QStringLiteral("path")).toString();

    const QString arch = QSysInfo::currentCpuArchitecture();
    const QString abi = arch.contains(QLatin1String("arm")) ? QStringLiteral("arm64-v8a") : QStringLiteral("x86_64");
    // Highest score wins; score() gets the match.
    auto pick = [&](const QRegularExpression &re, auto score) {
        QString best;
        double bestScore = -1;
        for (const QString &p : all) {
            const auto m = re.match(p);
            if (m.hasMatch() && score(m) > bestScore) {
                best = p;
                bestScore = score(m);
            }
        }
        return best;
    };
    auto num = [](const QRegularExpressionMatch &m) { return m.captured(1).toDouble(); };
    const QString image = pick(QRegularExpression(QStringLiteral("^system-images[;/]android-(\\d+(?:\\.\\d+)?)[;/]google_apis_playstore[;/]")
                                                  + QRegularExpression::escape(abi) + QStringLiteral("$")), num);
    const QString api = QRegularExpression(QStringLiteral("android-([\\d.]+)")).match(image).captured(1);
    const QRegularExpression platformRe(QStringLiteral("^platforms[;/]android-(\\d+(?:\\.\\d+)?)$"));
    QString platform;
    for (const QString &p : all)
        if (!api.isEmpty() && platformRe.match(p).captured(1) == api)
            platform = p;
    if (platform.isEmpty())
        platform = pick(platformRe, num);
    const QString buildTools = pick(QRegularExpression(QStringLiteral("^build-tools[;/](\\d+)\\.(\\d+)\\.(\\d+)$")),
                                    [](const QRegularExpressionMatch &m) {
        return m.captured(1).toDouble() * 1e6 + m.captured(2).toDouble() * 1e3 + m.captured(3).toDouble();
    });
    auto has = [&](const QString &p) { return all.contains(p) ? p : QString(); };

    struct Item { QString name, path, why; };
    const QList<Item> items = {
        {QStringLiteral("Platform-Tools"), has(QStringLiteral("platform-tools")),
         QStringLiteral("adb and fastboot: the link to phones and emulators (install apps, logcat, shell).")},
        {QStringLiteral("SDK Platform"), platform,
         QStringLiteral("The Android API your app is compiled against (compileSdk).")},
        {QStringLiteral("Build-Tools"), buildTools,
         QStringLiteral("Turns code and resources into an APK or bundle (aapt2, d8, zipalign, apksigner).")},
        {QStringLiteral("Emulator"), has(QStringLiteral("emulator")),
         QStringLiteral("Runs virtual Android phones on this computer.")},
        {QStringLiteral("System image"), image,
         QStringLiteral("The Android an emulator boots, with Google Play, for this CPU (%1).").arg(abi)},
    };

    QStringList toInstall;
    QVariantList rows;
    for (const Item &i : items) {
        const bool done = !i.path.isEmpty() && installed.contains(i.path);
        // --no-emulator: no emulator and no image (it only runs in the emulator).
        const bool skip = !emulator && (i.path == QLatin1String("emulator") || i.path == image);
        if (!i.path.isEmpty() && !done && !skip)
            toInstall << i.path;
        rows << QVariantMap{{"part", i.name}, {"package", i.path.isEmpty() ? QStringLiteral("(not offered)") : i.path},
                            {"status", done ? QStringLiteral("installed") : i.path.isEmpty() ? QString()
                                       : skip ? QStringLiteral("skipped") : QStringLiteral("to install")},
                            {"why", i.why}};
    }
    QString deviceId;
    for (const QVariant &v : cli.avd.devices()) {
        const QString id = v.toMap().value(QStringLiteral("id")).toString();
        for (const char *want : {"medium_phone", "pixel_9", "pixel_8", "pixel_7"})
            if (id == QLatin1String(want) && deviceId.isEmpty())
                deviceId = id;
    }
    const bool makeAvd = emulator && !image.isEmpty() && cli.avd.avds().isEmpty();
    if (makeAvd)
        toInstall.removeAll(image); // creating the AVD downloads it

    cli.table(rows, {QStringLiteral("part"), QStringLiteral("package"), QStringLiteral("status"), QStringLiteral("why")});
    if (cli.json)
        return 0;
    if (makeAvd)
        out << "\nAlso creates an emulator \"My Phone\" (" << (deviceId.isEmpty() ? QStringLiteral("default device") : deviceId)
            << ", " << image << ").\n";
    if (toInstall.isEmpty() && !makeAvd) {
        out << "\nEverything is in place.\n";
        return 0;
    }
    out << "\nInstalling accepts the Android SDK licenses.";
    out.flush();
    if (!yes) {
        out << " Continue? [Y/n] ";
        out.flush();
        const QString answer = QTextStream(stdin).readLine().trimmed().toLower();
        if (!answer.isEmpty() && !answer.startsWith(QLatin1Char('y')))
            return 0;
    } else {
        out << '\n';
    }
    out.flush();
    if (!toInstall.isEmpty()) {
        cli.sdk.installMany(toInstall);
        cli.wait();
    }
    if (makeAvd && cli.errors == 0) {
        cli.avd.createVirtualDevice({{"name", QStringLiteral("My Phone")}, {"image", image},
                                     {"device", deviceId}, {"config", QVariantMap{{"keyboard", "yes"}}}});
        cli.wait();
    }
    if (cli.errors == 0)
        out << "\nDone. Next: run 'kryu avd start My_Phone', and point ANDROID_HOME at "
            << cli.settings.sdkPath() << " (the Kryu app's Environment page does that).\n";
    return cli.errors > 0 ? 1 : 0;
}

static int usageError(const QString &msg)
{
    err << msg << "\nRun 'kryu --help' for the commands.\n";
    return 2;
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("kryu"));
    QCoreApplication::setApplicationVersion(QStringLiteral(KRYU_VERSION));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Kryu: SDK Manager for Android, command line.\n\n")
                                     + QString::fromUtf8(kUsage));
    parser.addHelpOption();
    // Qt's addVersionOption() takes -v, which is --verbose here.
    const QCommandLineOption versionOpt({QStringLiteral("V"), QStringLiteral("version")},
                                        QStringLiteral("Show the version."));
    parser.addOption(versionOpt);
    const QCommandLineOption jsonOpt(QStringLiteral("json"), QStringLiteral("Print lists as JSON."));
    const QCommandLineOption verboseOpt({QStringLiteral("v"), QStringLiteral("verbose")},
                                        QStringLiteral("Show debug messages."));
    const QCommandLineOption serialOpt({QStringLiteral("s"), QStringLiteral("serial")},
                                       QStringLiteral("Device to use."), QStringLiteral("serial"));
    const QCommandLineOption imageOpt(QStringLiteral("image"), QStringLiteral("System image for avd create."),
                                      QStringLiteral("path"));
    const QCommandLineOption deviceOpt(QStringLiteral("device"), QStringLiteral("Hardware profile id for avd create."),
                                       QStringLiteral("id"));
    const QCommandLineOption availableOpt(QStringLiteral("available"), QStringLiteral("sdk list: packages not installed."));
    const QCommandLineOption updatesOpt(QStringLiteral("updates"), QStringLiteral("sdk list: updates only."));
    const QCommandLineOption yesOpt({QStringLiteral("y"), QStringLiteral("yes")}, QStringLiteral("sdk starter: don't ask."));
    const QCommandLineOption noEmuOpt(QStringLiteral("no-emulator"), QStringLiteral("sdk starter: skip the emulator, its system image and the first AVD."));
    const QCommandLineOption headlessOpt(QStringLiteral("headless"), QStringLiteral("avd start: no emulator window."));
    const QCommandLineOption httpOpt(QStringLiteral("http"), QStringLiteral("mcp: serve over HTTP instead of stdio."));
    const QCommandLineOption hostOpt(QStringLiteral("host"), QStringLiteral("mcp --http: bind address (default from Settings)."), QStringLiteral("addr"));
    const QCommandLineOption portOpt(QStringLiteral("port"), QStringLiteral("mcp --http: listen port (default from Settings)."), QStringLiteral("port"));
    const QCommandLineOption keyOpt(QStringLiteral("key"), QStringLiteral("mcp: API key (overrides KRYU_MCP_KEY env var)."), QStringLiteral("secret"));
    parser.addOptions({jsonOpt, verboseOpt, serialOpt, imageOpt, deviceOpt, availableOpt, updatesOpt, yesOpt, noEmuOpt, headlessOpt, httpOpt, hostOpt, portOpt, keyOpt});
    parser.process(app);
    if (parser.isSet(versionOpt))
        parser.showVersion();

    const QStringList args = parser.positionalArguments();
    if (args.isEmpty()) {
        out << parser.helpText();
        return 0;
    }
    const QString group = args.value(0);
    const QString cmd = args.value(1);
    const QStringList rest = args.mid(2);

    Cli cli;
    cli.json = parser.isSet(jsonOpt);
    const bool verbose = parser.isSet(verboseOpt);
    // Backend messages are the progress output; they go to stderr so that
    // stdout stays clean for lists and JSON.
    QObject::connect(&cli.log, &QAbstractItemModel::rowsInserted, &app,
                     [&](const QModelIndex &, int first, int last) {
        for (int row = first; row <= last; ++row) {
            const QModelIndex i = cli.log.index(row);
            const int level = cli.log.data(i, LogModel::LevelRole).toInt();
            if (level == LogModel::DebugLevel && !verbose)
                continue;
            if (level == LogModel::ErrorLevel)
                ++cli.errors;
            const char *tag = level == LogModel::ErrorLevel ? "error: "
                            : level == LogModel::WarningLevel ? "warning: " : "";
            err << tag << cli.log.data(i, LogModel::MessageRole).toString() << '\n';
            err.flush();
        }
    });
    // Progress of SDK work on stderr: one line redrawn in a terminal, a new
    // line per change of title otherwise (logs, pipes).
    QObject::connect(&cli.sdk, &SdkManager::taskChanged, &app, [&cli] {
        static QString lastTitle;
        static const bool tty = isatty(fileno(stderr));
        const QString title = cli.sdk.taskTitle();
        if (title.isEmpty() || cli.json) {
            if (tty && !lastTitle.isEmpty())
                err << '\n';
            lastTitle.clear();
            err.flush();
            return;
        }
        const int p = cli.sdk.taskProgress();
        QString line = (p >= 0 ? QStringLiteral("[%1%] ").arg(p, 3) : QStringLiteral("[ … ] ")) + title;
        if (!cli.sdk.taskDetail().isEmpty())
            line += QStringLiteral(" · ") + cli.sdk.taskDetail();
        if (tty)
            err << '\r' << line.left(118).leftJustified(118);
        else if (title != lastTitle)
            err << line << '\n';
        lastTitle = title;
        err.flush();
    });
    auto done = [&] { return cli.errors > 0 ? 1 : 0; };

    if (group == QLatin1String("sdk")) {
        if (cmd == QLatin1String("list")) {
            cli.sdk.refresh();
            cli.wait();
            cli.table(parser.isSet(updatesOpt) ? cli.sdk.updates()
                      : parser.isSet(availableOpt) ? cli.sdk.available() : cli.sdk.installed(),
                      {QStringLiteral("path"), QStringLiteral("version"), QStringLiteral("description")});
        } else if (cmd == QLatin1String("install") || cmd == QLatin1String("uninstall")) {
            if (rest.isEmpty())
                return usageError(QStringLiteral("Name at least one package."));
            cmd == QLatin1String("install") ? cli.sdk.installMany(rest) : cli.sdk.uninstallMany(rest);
            cli.wait();
        } else if (cmd == QLatin1String("update")) {
            cli.sdk.update();
            cli.wait();
        } else if (cmd == QLatin1String("licenses")) {
            cli.sdk.acceptLicenses();
            cli.wait();
        } else if (cmd == QLatin1String("starter")) {
            return starter(cli, parser.isSet(yesOpt), !parser.isSet(noEmuOpt));
        } else if (cmd == QLatin1String("setup")) {
            cli.sdk.installCmdlineTools();
            cli.wait();
        } else {
            return usageError(QStringLiteral("Unknown sdk command '%1'.").arg(cmd));
        }
        return done();
    }

    if (group == QLatin1String("avd")) {
        if (cmd == QLatin1String("list")) {
            cli.avd.scanAvds();
            const QVariantList running = cli.devices();
            QVariantList rows;
            for (const QVariant &v : cli.avd.avds()) {
                QVariantMap m = v.toMap();
                m[QStringLiteral("status")] = QStringLiteral("stopped");
                for (const QVariant &d : running)
                    if (d.toMap().value(QStringLiteral("avdName")) == m.value(QStringLiteral("name"))) {
                        m[QStringLiteral("status")] = QStringLiteral("running");
                        m[QStringLiteral("serial")] = d.toMap().value(QStringLiteral("serial"));
                    }
                rows << m;
            }
            cli.table(rows, {QStringLiteral("name"), QStringLiteral("device"), QStringLiteral("abi"),
                             QStringLiteral("status"), QStringLiteral("serial")});
        } else if (cmd == QLatin1String("images")) {
            cli.sdk.refresh();
            cli.wait();
            QVariantList rows = cli.avd.imageCatalog();
            for (QVariant &v : rows) {
                QVariantMap m = v.toMap();
                m[QStringLiteral("installed")] = m.value(QStringLiteral("installed")).toBool() ? "yes" : "";
                v = m;
            }
            cli.table(rows, {QStringLiteral("path"), QStringLiteral("api"), QStringLiteral("installed")});
        } else if (cmd == QLatin1String("profiles")) {
            cli.avd.refresh();
            cli.wait();
            cli.table(cli.avd.devices(), {QStringLiteral("id"), QStringLiteral("name"), QStringLiteral("category")});
        } else if (cmd == QLatin1String("create")) {
            if (rest.isEmpty() || !parser.isSet(imageOpt))
                return usageError(QStringLiteral("Usage: kryu avd create <name> --image <path> [--device <id>]"));
            cli.sdk.refresh(); // which images are already installed
            cli.wait();
            cli.avd.createVirtualDevice({{"name", rest.first()},
                                         {"image", parser.value(imageOpt)},
                                         {"device", parser.value(deviceOpt)},
                                         {"config", QVariantMap{{"keyboard", "yes"}}}});
            cli.wait();
        } else if (cmd == QLatin1String("start")) {
            if (rest.isEmpty())
                return usageError(QStringLiteral("Name the AVD to start."));
            cli.avd.launchAvd(rest.first(), parser.isSet(headlessOpt));
        } else if (cmd == QLatin1String("stop")) {
            if (rest.isEmpty())
                return usageError(QStringLiteral("Name the AVD to stop."));
            const QString serial = cli.runningSerial(rest.first());
            if (serial.isEmpty()) {
                err << "'" << rest.first() << "' is not running.\n";
                return 1;
            }
            cli.adb.stopEmulator(serial);
            cli.wait();
        } else if (cmd == QLatin1String("delete")) {
            if (rest.isEmpty())
                return usageError(QStringLiteral("Name the AVD to delete."));
            cli.avd.scanAvds();
            bool known = false;
            for (const QVariant &v : cli.avd.avds())
                known |= v.toMap().value(QStringLiteral("name")) == rest.first();
            if (!known) {
                err << "No AVD named '" << rest.first() << "'.\n";
                return 1;
            }
            if (!cli.runningSerial(rest.first()).isEmpty()) {
                err << "'" << rest.first() << "' is running: stop it first.\n";
                return 1;
            }
            cli.avd.deleteAvd(rest.first());
        } else {
            return usageError(QStringLiteral("Unknown avd command '%1'.").arg(cmd));
        }
        return done();
    }

    if (group == QLatin1String("devices") || group == QLatin1String("device")) {
        const QString given = parser.value(serialOpt);
        if (cmd.isEmpty() || cmd == QLatin1String("list")) {
            cli.table(cli.devices(), {QStringLiteral("serial"), QStringLiteral("state"), QStringLiteral("name"),
                                      QStringLiteral("android")});
        } else if (cmd == QLatin1String("connect") && rest.size() == 1) {
            cli.adb.connectDevice(rest.first());
            cli.wait();
        } else if (cmd == QLatin1String("pair") && rest.size() == 2) {
            cli.adb.pair(rest.at(0), rest.at(1));
            cli.wait();
        } else if (cmd == QLatin1String("disconnect") && rest.size() == 1) {
            cli.adb.disconnectDevice(rest.first());
            cli.wait();
        } else if (cmd == QLatin1String("install") && rest.size() == 1) {
            if (!QFileInfo(rest.first()).isFile()) {
                err << "No such file: " << rest.first() << '\n';
                return 1;
            }
            const QString serial = cli.serial(given);
            if (serial.isEmpty())
                return 1;
            cli.adb.installApk(serial, QFileInfo(rest.first()).absoluteFilePath());
            cli.wait();
        } else if (cmd == QLatin1String("screenshot") && rest.isEmpty()) {
            const QString serial = cli.serial(given);
            if (serial.isEmpty())
                return 1;
            cli.adb.screenshot(serial);
            cli.wait();
        } else if (cmd == QLatin1String("reboot") && rest.size() <= 1) {
            const QString serial = cli.serial(given);
            if (serial.isEmpty())
                return 1;
            cli.adb.reboot(serial, rest.value(0));
            cli.wait();
        } else {
            return usageError(QStringLiteral("Unknown or incomplete devices command '%1'.").arg(args.mid(1).join(' ')));
        }
        return done();
    }

    if (group == QLatin1String("java")) {
        if (cmd == QLatin1String("use") && rest.size() == 1
            && QStringList{QStringLiteral("kryu"), QStringLiteral("system"), QStringLiteral("custom")}.contains(rest.first())) {
            cli.settings.setJavaSource(rest.first());
            if (rest.first() == QLatin1String("kryu") && !cli.java.installed()) {
                cli.java.install();
                cli.wait();
            }
        } else if (cmd == QLatin1String("install") && rest.isEmpty()) {
            cli.java.install();
            cli.wait();
        } else if (!cmd.isEmpty() && cmd != QLatin1String("show")) {
            return usageError(QStringLiteral("Unknown or incomplete java command '%1'.").arg(args.mid(1).join(' ')));
        }
        const QVariantMap info{{"source", cli.settings.javaSource()},
                               {"java", cli.settings.toolsJava()},
                               {"jbr", cli.java.installed() ? cli.java.version() : QString()}};
        if (cli.json)
            out << QJsonDocument::fromVariant(info).toJson();
        else
            out << "source: " << info.value("source").toString() << '\n'
                << "java:   " << (info.value("java").toString().isEmpty() ? QStringLiteral("(none found)") : info.value("java").toString()) << '\n'
                << "JBR:    " << (info.value("jbr").toString().isEmpty() ? QStringLiteral("not downloaded") : info.value("jbr").toString()) << '\n';
        out.flush();
        return cli.settings.toolsJava().isEmpty() ? 1 : done();
    }

    if (group == QLatin1String("mcp")) {
        EnvManager env(&cli.settings, &cli.log);
        SystemInfo sysInfo(&cli.settings);
        McpServer mcp(&cli.settings, &cli.log, &cli.sdk, &cli.avd, &cli.adb, &env, &sysInfo);
        if (parser.isSet(hostOpt))
            mcp.setHostOverride(parser.value(hostOpt));
        if (parser.isSet(portOpt))
            mcp.setPortOverride(parser.value(portOpt).toInt());
        if (parser.isSet(keyOpt))
            mcp.setApiKeyOverride(parser.value(keyOpt), true);

        if (parser.isSet(httpOpt)) {
            if (!mcp.startHttp()) {
                err << mcp.lastError() << '\n';
                return 1;
            }
            err << "MCP HTTP server listening at " << mcp.endpoint() << '\n';
            err.flush();
            return app.exec();
        }

        const QString providedKey = parser.isSet(keyOpt)
                                        ? parser.value(keyOpt)
                                        : qEnvironmentVariable("KRYU_MCP_KEY");
        if (!mcp.startStdio(providedKey))
            return 1;
        QObject::connect(&mcp, &McpServer::stdioClosed, &app, &QCoreApplication::quit);
        return app.exec();
    }

    return usageError(QStringLiteral("Unknown command '%1'.").arg(group));
}
