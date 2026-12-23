// kryu: command-line front end to the same backends the app uses.
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QEventLoop>
#include <QFileInfo>
#include <QJsonDocument>
#include <QProcess>
#include <QTextStream>
#include <QTimer>

#include "backend/adbmanager.h"
#include "backend/appsettings.h"
#include "backend/avdmanager.h"
#include "backend/commandrunner.h"
#include "backend/logmodel.h"
#include "backend/sdkmanager.h"

static QTextStream out(stdout);
static QTextStream err(stderr);

static const char *kUsage = R"(Commands:
  sdk list [--available | --updates]   installed packages (or the others)
  sdk install <package>...             install packages, e.g. platforms/android-36
  sdk uninstall <package>...
  sdk update                           update every installed package
  sdk licenses                         accept the SDK licenses
  sdk setup                            download the command-line tools
  avd list                             virtual devices and whether they run
  avd images                           system images (installed and downloadable)
  avd profiles                         hardware profiles for --device
  avd create <name> --image <path> [--device <id>]
  avd start <name>
  avd stop <name>
  avd delete <name>
  devices [list]                       connected phones and emulators
  devices connect <host:port>
  devices pair <host:port> <code>
  devices disconnect <serial>
  devices install <apk> [-s serial]
  devices screenshot [-s serial]       saved to Pictures/Kryu
  devices reboot [recovery | bootloader] [-s serial]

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
    int errors = 0;
    bool json = false;

    bool idle()
    {
        return !sdk.busy() && sdk.downloadProgress() < 0 && !avd.busy()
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
    parser.addOptions({jsonOpt, verboseOpt, serialOpt, imageOpt, deviceOpt, availableOpt, updatesOpt});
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
            cli.avd.launchAvd(rest.first());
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

    return usageError(QStringLiteral("Unknown command '%1'.").arg(group));
}
