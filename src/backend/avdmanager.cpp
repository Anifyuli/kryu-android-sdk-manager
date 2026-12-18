#include "avdmanager.h"

#include "appsettings.h"
#include "commandrunner.h"
#include "logmodel.h"
#include "sdkmanager.h"

#include <algorithm>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTextStream>

AvdManager::AvdManager(AppSettings *settings, SdkManager *sdk, CommandRunner *runner,
                       LogModel *log, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_sdk(sdk)
    , m_runner(runner)
    , m_log(log)
{
    connect(m_runner, &CommandRunner::commandFinished, this, &AvdManager::onRunnerFinished);
    connect(m_runner, &CommandRunner::busyChanged, this, &AvdManager::busyChanged);
}

bool AvdManager::busy() const { return m_runner->busy(); }
QVariantList AvdManager::avds() const { return m_avds; }
QVariantList AvdManager::systemImages() const { return m_systemImages; }
QVariantList AvdManager::devices() const { return m_devices; }

QString AvdManager::avdHome() const
{
    return QDir::homePath() + QStringLiteral("/.android/avd");
}

QString AvdManager::avdmanagerPath() const
{
    if (m_settings->toolsSource() == QLatin1String("system")) {
#ifdef Q_OS_WIN
        const QString sys = QStandardPaths::findExecutable(QStringLiteral("avdmanager.bat"));
#else
        const QString sys = QStandardPaths::findExecutable(QStringLiteral("avdmanager"));
#endif
        if (!sys.isEmpty())
            return sys;
    }
    const QString base = m_settings->sdkPath() + QStringLiteral("/cmdline-tools/latest/bin/");
#ifdef Q_OS_WIN
    const QString candidate = base + QStringLiteral("avdmanager.bat");
#else
    const QString candidate = base + QStringLiteral("avdmanager");
#endif
    return QFileInfo::exists(candidate) ? candidate : QString();
}

QString AvdManager::shellQuote(const QString &value) const
{
    return QLatin1Char('\'') + QString(value).replace(QLatin1Char('\''), QStringLiteral("'\\''"))
           + QLatin1Char('\'');
}

void AvdManager::refresh()
{
    scanAvds();

    // System images: installed packages under system-images;*
    m_systemImages.clear();
    const QVariantList installed = m_sdk->installed();
    for (const QVariant &entry : installed) {
        const QVariantMap map = entry.toMap();
        const QString path = map.value(QStringLiteral("path")).toString();
        if (!path.startsWith(QLatin1String("system-images;")))
            continue;
        m_systemImages.append(QVariantMap{
            {"path", path},
            {"description", map.value(QStringLiteral("description"))},
        });
    }
    emit systemImagesChanged();

    // Device definitions from `avdmanager list device`.
    const QString tool = avdmanagerPath();
    if (tool.isEmpty()) {
        m_devices.clear();
        emit devicesChanged();
        return;
    }
    m_pendingAction = QStringLiteral("devices");
    m_runner->run(tool, {QStringLiteral("list"), QStringLiteral("device")},
                  m_settings->sdkPath());
}

void AvdManager::scanAvds()
{
    m_avds.clear();
    const QDir dir(avdHome());
    const QStringList inis = dir.entryList({QStringLiteral("*.ini")}, QDir::Files);
    for (const QString &iniName : inis) {
        const QString iniPath = dir.absoluteFilePath(iniName);
        QFile file(iniPath);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        QString avdPath;
        QString target;
        QTextStream in(&file);
        while (!in.atEnd()) {
            const QString line = in.readLine().trimmed();
            if (line.startsWith(QLatin1String("path=")))
                avdPath = line.mid(5);
            else if (line.startsWith(QLatin1String("target=")))
                target = line.mid(7);
        }
        const QString name = iniName.left(iniName.size() - 4); // strip ".ini"
        QVariantMap entry{
            {"name", name},
            {"path", avdPath},
            {"target", target},
        };
        // Read a couple of useful fields from config.ini when present.
        const QString configPath = avdPath + QStringLiteral("/config.ini");
        QFile config(configPath);
        if (config.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream cfg(&config);
            while (!cfg.atEnd()) {
                const QString line = cfg.readLine().trimmed();
                if (line.startsWith(QLatin1String("hw.ramSize=")))
                    entry[QStringLiteral("ramSize")] = line.mid(11);
                else if (line.startsWith(QLatin1String("image.sysdir.1=")))
                    entry[QStringLiteral("sysdir")] = line.mid(15);
                else if (line.startsWith(QLatin1String("abi.type=")))
                    entry[QStringLiteral("abi")] = line.mid(9);
            }
        }
        m_avds.append(entry);
    }
    std::sort(m_avds.begin(), m_avds.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("name")).toString()
               < b.toMap().value(QStringLiteral("name")).toString();
    });
    emit avdsChanged();
}

void AvdManager::parseDevices(const QString &output)
{
    m_devices.clear();
    // `avdmanager list device` prints blocks separated by blank-ish lines:
    //   id: 0 or "pixel_6"
    //   Name: Pixel 6
    //   ...
    QString currentId;
    QString currentName;
    const QStringList lines = output.split(QLatin1Char('\n'));
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1String("id:"), Qt::CaseInsensitive)) {
            if (!currentId.isEmpty())
                m_devices.append(QVariantMap{{"id", currentId}, {"name", currentName}});
            currentId = line.mid(3).trimmed();
            currentName.clear();
        } else if (line.startsWith(QLatin1String("Name:"), Qt::CaseInsensitive)
                   && currentId.isEmpty() == false && currentName.isEmpty()) {
            currentName = line.mid(5).trimmed();
        }
    }
    if (!currentId.isEmpty())
        m_devices.append(QVariantMap{{"id", currentId}, {"name", currentName}});
    emit devicesChanged();
}

void AvdManager::createAvd(const QString &name, const QString &systemImage,
                           const QString &deviceId)
{
    if (name.trimmed().isEmpty() || systemImage.isEmpty()) {
        m_log->warning(tr("AVD name and system image are required."));
        return;
    }
    const QString tool = avdmanagerPath();
    if (tool.isEmpty()) {
        m_log->error(tr("avdmanager not found. Install command-line tools first."));
        return;
    }
    m_pendingAction = QStringLiteral("create:%1").arg(name);
    QStringList args{QStringLiteral("create"), QStringLiteral("avd"),
                     QStringLiteral("-n"), name,
                     QStringLiteral("-k"), systemImage};
    if (!deviceId.isEmpty())
        args << QStringLiteral("-d") << deviceId;
    args << QStringLiteral("--force");
    // avdmanager asks "Do you wish to create a custom hardware profile? [no]"
    // Pipe the answer through the shell to avoid stdin races.
    QStringList quoted{shellQuote(tool)};
    for (const QString &a : args)
        quoted << shellQuote(a);
    m_runner->runShell(QStringLiteral("printf 'no\\n' | %1").arg(quoted.join(QLatin1Char(' '))),
                       m_settings->sdkPath());
    m_log->info(tr("Creating AVD '%1' …").arg(name));
}

void AvdManager::deleteAvd(const QString &name)
{
    if (name.isEmpty())
        return;
    const QString iniPath = avdHome() + QLatin1Char('/') + name + QStringLiteral(".ini");
    QFile ini(iniPath);
    QString avdPath = avdHome() + QLatin1Char('/') + name + QStringLiteral(".avd");
    if (ini.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&ini);
        while (!in.atEnd()) {
            const QString line = in.readLine().trimmed();
            if (line.startsWith(QLatin1String("path="))) {
                avdPath = line.mid(5);
                break;
            }
        }
    }
    QFile::remove(iniPath);
    QDir(avdPath).removeRecursively();
    m_log->info(tr("Deleted AVD '%1'.").arg(name));
    scanAvds();
}

void AvdManager::launchAvd(const QString &name)
{
    if (name.isEmpty())
        return;
    const QString emulator = m_sdk->emulatorPath();
    if (emulator.isEmpty()) {
        m_log->error(tr("Emulator binary not found. Install the 'emulator' package."));
        return;
    }
    const bool ok = QProcess::startDetached(emulator, {QStringLiteral("-avd"), name});
    if (ok)
        m_log->info(tr("Launching emulator '%1' …").arg(name));
    else
        m_log->error(tr("Failed to launch emulator '%1'.").arg(name));
}

void AvdManager::onRunnerFinished(int exitCode, const QString &output)
{
    const QString action = m_pendingAction;
    m_pendingAction.clear();
    if (action == QLatin1String("devices")) {
        if (exitCode == 0)
            parseDevices(output);
        else
            m_log->warning(tr("Could not list device definitions."));
        return;
    }
    if (action.startsWith(QLatin1String("create:"))) {
        const QString name = action.mid(7);
        if (exitCode == 0) {
            m_log->info(tr("AVD '%1' created.").arg(name));
            scanAvds();
        } else {
            m_log->error(tr("Failed to create AVD '%1' (exit %1).").arg(name).arg(exitCode));
        }
    }
}
