#include "sdkmanager.h"

#include "appsettings.h"
#include "commandrunner.h"
#include "logmodel.h"

#include <algorithm>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStandardPaths>
#include <QUrl>

SdkManager::SdkManager(AppSettings *settings, CommandRunner *runner, LogModel *log,
                       QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_runner(runner)
    , m_log(log)
    , m_network(new QNetworkAccessManager(this))
{
    connect(m_runner, &CommandRunner::commandFinished, this, &SdkManager::onRunnerFinished);
    connect(m_runner, &CommandRunner::outputReceived, this, &SdkManager::onRunnerOutput);
    connect(m_runner, &CommandRunner::busyChanged, this, &SdkManager::busyChanged);
    connect(m_settings, &AppSettings::sdkPathChanged, this, [this] {
        emit sdkPathChanged();
        emit statusChanged();
    });
}

QString SdkManager::sdkPath() const { return m_settings->sdkPath(); }
bool SdkManager::busy() const { return m_runner->busy(); }
int SdkManager::downloadProgress() const { return m_downloadProgress; }

QString SdkManager::sdkmanagerPath() const
{
    // "system" mode: prefer executables provided by the OS/distro packages.
    if (m_settings->toolsSource() == QLatin1String("system")) {
#ifdef Q_OS_WIN
        const QString sys = QStandardPaths::findExecutable(QStringLiteral("sdkmanager.bat"));
#else
        const QString sys = QStandardPaths::findExecutable(QStringLiteral("sdkmanager"));
#endif
        if (!sys.isEmpty())
            return sys;
    }
    const QString base = m_settings->sdkPath() + QStringLiteral("/cmdline-tools/latest/bin/");
#ifdef Q_OS_WIN
    const QString candidate = base + QStringLiteral("sdkmanager.bat");
#else
    const QString candidate = base + QStringLiteral("sdkmanager");
#endif
    return QFileInfo::exists(candidate) ? candidate : QString();
}

bool SdkManager::cmdlineToolsInstalled() const
{
    return !sdkmanagerPath().isEmpty();
}

QString SdkManager::platformToolsPath() const
{
    return m_settings->sdkPath() + QStringLiteral("/platform-tools");
}

QString SdkManager::emulatorPath() const
{
    if (m_settings->toolsSource() == QLatin1String("system")) {
        const QString sys = QStandardPaths::findExecutable(QStringLiteral("emulator"));
        if (!sys.isEmpty())
            return sys;
    }
    const QString dir = m_settings->sdkPath() + QStringLiteral("/emulator");
#ifdef Q_OS_WIN
    const QString exe = dir + QStringLiteral("/emulator.exe");
#else
    const QString exe = dir + QStringLiteral("/emulator");
#endif
    return QFileInfo::exists(exe) ? exe : QString();
}

QVariantList SdkManager::installed() const
{
    QVariantList list;
    for (const SdkPackage &p : m_parsedInstalled)
        list.append(QVariantMap{{"path", p.path}, {"version", p.version},
                                {"description", p.description}, {"location", p.location}});
    return list;
}

QVariantList SdkManager::available() const
{
    QVariantList list;
    for (const SdkPackage &p : m_parsedAvailable)
        list.append(QVariantMap{{"path", p.path}, {"version", p.version},
                                {"description", p.description}, {"location", p.location}});
    return list;
}

QVariantList SdkManager::updates() const
{
    QVariantList list;
    for (const SdkPackage &p : m_parsedUpdates)
        list.append(QVariantMap{{"path", p.path}, {"version", p.version},
                                {"description", p.description}, {"location", p.location}});
    return list;
}

QString SdkManager::shellQuote(const QString &value) const
{
    return QLatin1Char('\'') + QString(value).replace(QLatin1Char('\''), QStringLiteral("'\\''"))
           + QLatin1Char('\'');
}

void SdkManager::refresh()
{
    if (!cmdlineToolsInstalled()) {
        m_parsedInstalled.clear();
        m_parsedAvailable.clear();
        m_parsedUpdates.clear();
        emit packagesChanged();
        emit statusChanged();
        m_log->info(tr("Command-line tools not installed yet."));
        return;
    }
    m_pendingAction = QStringLiteral("list");
    runSdkmanager({QStringLiteral("--list")});
}

void SdkManager::install(const QString &path)
{
    if (path.isEmpty())
        return;
    m_log->info(tr("Installing %1 …").arg(path));
    enqueueAction(QStringLiteral("install:%1").arg(path), {path}, true);
}

void SdkManager::uninstall(const QString &path)
{
    if (path.isEmpty())
        return;
    m_log->info(tr("Uninstalling %1 …").arg(path));
    enqueueAction(QStringLiteral("uninstall:%1").arg(path),
                  {QStringLiteral("--uninstall"), path}, false);
}

void SdkManager::installMany(const QStringList &paths)
{
    if (paths.isEmpty())
        return;
    m_log->info(tr("Installing %1 packages …").arg(paths.size()));
    enqueueAction(QStringLiteral("installBatch"), paths, true);
}

void SdkManager::uninstallMany(const QStringList &paths)
{
    if (paths.isEmpty())
        return;
    m_log->info(tr("Uninstalling %1 packages …").arg(paths.size()));
    QStringList args = {QStringLiteral("--uninstall")};
    args += paths;
    enqueueAction(QStringLiteral("uninstallBatch"), args, false);
}

void SdkManager::enqueueAction(const QString &doneAction, const QStringList &args,
                               bool needsLicenses)
{
    if (m_runner->busy() || !m_pendingAction.isEmpty()) {
        m_actionQueue.append(QVariantMap{{"action", doneAction}, {"args", args},
                                         {"licenses", needsLicenses}});
        return;
    }
    beginAction(doneAction, args, needsLicenses);
}

void SdkManager::beginAction(const QString &doneAction, const QStringList &args,
                             bool needsLicenses)
{
    if (needsLicenses) {
        m_doneAction = doneAction;
        m_nextArgs = args;
        m_pendingAction = QStringLiteral("licenses");
        runSdkmanager({QStringLiteral("--licenses")}, true);
    } else {
        m_pendingAction = doneAction;
        runSdkmanager(args);
    }
}

void SdkManager::startNextAction()
{
    if (m_actionQueue.isEmpty()) {
        refresh();
        return;
    }
    const QVariantMap item = m_actionQueue.takeFirst().toMap();
    beginAction(item.value(QStringLiteral("action")).toString(),
                item.value(QStringLiteral("args")).toStringList(),
                item.value(QStringLiteral("licenses")).toBool());
}

void SdkManager::update()
{
    m_log->info(tr("Checking for SDK updates …"));
    enqueueAction(QStringLiteral("update"), {QStringLiteral("--update")}, true);
}

void SdkManager::acceptLicenses()
{
    m_doneAction.clear();
    m_nextArgs.clear();
    m_pendingAction = QStringLiteral("licenses");
    m_log->info(tr("Accepting SDK licenses …"));
    runSdkmanager({QStringLiteral("--licenses")}, true);
}

void SdkManager::runSdkmanager(const QStringList &arguments, bool autoAcceptLicenses)
{
    const QString tool = sdkmanagerPath();
    if (tool.isEmpty()) {
        m_log->error(tr("sdkmanager not found. Install the command-line tools first."));
        return;
    }
    m_autoAcceptLicenses = autoAcceptLicenses;
    m_pendingOutput.clear();
    m_runner->run(tool, arguments, m_settings->sdkPath());
}

void SdkManager::onRunnerOutput(const QString &text)
{
    if (!m_autoAcceptLicenses)
        return;
    m_pendingOutput += text;
    int idx;
    while ((idx = m_pendingOutput.indexOf(QLatin1Char('\n'))) >= 0) {
        const QString line = m_pendingOutput.left(idx);
        m_pendingOutput.remove(0, idx + 1);
        if (line.contains(QLatin1String("y/N"), Qt::CaseInsensitive)
            || line.contains(QLatin1String("Accept?"), Qt::CaseInsensitive)) {
            m_runner->sendInput(QByteArrayLiteral("y\n"));
        }
    }
}

namespace {
SdkPackage parsePackageLine(const QString &line)
{
    const QStringList cols = line.split(QLatin1Char('|'));
    if (cols.size() < 2)
        return {};
    SdkPackage pkg;
    pkg.path = cols.at(0).trimmed();
    pkg.version = cols.at(1).trimmed();
    // Description is the second-to-last column when a location column exists,
    // otherwise everything after the version.
    if (cols.size() >= 4) {
        pkg.description = cols.at(2).trimmed();
        pkg.location = cols.at(cols.size() - 1).trimmed();
    } else {
        pkg.description = cols.mid(2).join(QLatin1Char('|')).trimmed();
    }
    return pkg;
}

bool isPackageLine(const QString &line)
{
    const QString trimmed = line.trimmed();
    if (!trimmed.contains(QLatin1Char('|')))
        return false;
    if (trimmed.startsWith(QLatin1String("Path"), Qt::CaseInsensitive))
        return false;
    if (trimmed.startsWith(QLatin1String("---")))
        return false;
    const QString path = trimmed.section(QLatin1Char('|'), 0, 0).trimmed();
    return path.contains(QLatin1Char(';'));
}
} // namespace

void SdkManager::parsePackageList(const QString &output)
{
    m_parsedInstalled.clear();
    m_parsedAvailable.clear();
    m_parsedUpdates.clear();

    enum class Section { None, Installed, Available, Updates } section = Section::None;
    const QStringList lines = output.split(QLatin1Char('\n'));
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1String("Installed packages"), Qt::CaseInsensitive)) {
            section = Section::Installed;
            continue;
        }
        if (line.startsWith(QLatin1String("Available Packages"), Qt::CaseInsensitive)
            || line.startsWith(QLatin1String("Available packages"), Qt::CaseInsensitive)) {
            section = Section::Available;
            continue;
        }
        if (line.startsWith(QLatin1String("Available Updates"), Qt::CaseInsensitive)) {
            section = Section::Updates;
            continue;
        }
        if (line.startsWith(QLatin1String("Obsolete"), Qt::CaseInsensitive)) {
            section = Section::None;
            continue;
        }
        if (!isPackageLine(raw))
            continue;
        const SdkPackage pkg = parsePackageLine(raw);
        if (pkg.path.isEmpty())
            continue;
        switch (section) {
        case Section::Installed: m_parsedInstalled.append(pkg); break;
        case Section::Available: m_parsedAvailable.append(pkg); break;
        case Section::Updates: m_parsedUpdates.append(pkg); break;
        case Section::None: break;
        }
    }

    // Available packages that are already installed are redundant; keep only
    // entries that are not installed, and drop installed entries that also
    // appear under updates.
    QStringList installedPaths;
    for (const SdkPackage &p : m_parsedInstalled)
        installedPaths.append(p.path);

    QVector<SdkPackage> filtered;
    for (const SdkPackage &p : m_parsedAvailable) {
        if (!installedPaths.contains(p.path))
            filtered.append(p);
    }
    m_parsedAvailable = filtered;

    auto byPath = [](const SdkPackage &a, const SdkPackage &b) { return a.path < b.path; };
    std::sort(m_parsedInstalled.begin(), m_parsedInstalled.end(), byPath);
    std::sort(m_parsedAvailable.begin(), m_parsedAvailable.end(), byPath);
    std::sort(m_parsedUpdates.begin(), m_parsedUpdates.end(), byPath);
}

void SdkManager::applyParsedPackages()
{
    emit packagesChanged();
}

void SdkManager::onRunnerFinished(int exitCode, const QString &output)
{
    if (m_extractingTools) {
        m_extractingTools = false;
        QFile::remove(m_downloadFilePath);
        if (exitCode == 0 && output.contains(QLatin1String("KRYU_TOOLS_OK"))) {
            m_log->info(tr("Command-line tools installed."));
            emit statusChanged();
            refresh();
        } else {
            m_log->error(tr("Failed to extract command-line tools (exit %1).").arg(exitCode));
        }
        return;
    }

    const QString action = m_pendingAction;
    m_autoAcceptLicenses = false;
    m_pendingOutput.clear();

    if (action == QLatin1String("list")) {
        if (exitCode == 0) {
            parsePackageList(output);
            applyParsedPackages();
            m_log->info(tr("Package list refreshed: %1 installed, %2 available.")
                            .arg(m_parsedInstalled.size())
                            .arg(m_parsedAvailable.size()));
        } else {
            m_log->error(tr("sdkmanager --list failed (exit %1).").arg(exitCode));
        }
        return;
    }

    // License step finished — run the queued real action.
    if (action == QLatin1String("licenses") && !m_doneAction.isEmpty()) {
        if (exitCode != 0) {
            m_log->error(tr("License acceptance failed (exit %1).").arg(exitCode));
            m_doneAction.clear();
            m_nextArgs.clear();
            return;
        }
        const QString done = m_doneAction;
        const QStringList args = m_nextArgs;
        m_doneAction.clear();
        m_nextArgs.clear();
        m_pendingAction = done;
        runSdkmanager(args, true);
        return;
    }

    if (exitCode != 0) {
        m_log->error(tr("Command failed (exit %1): %2").arg(exitCode).arg(action));
        return;
    }

    if (action == QLatin1String("licenses")) {
        m_log->info(tr("Licenses accepted."));
        startNextAction();
        return;
    }

    if (action.startsWith(QLatin1String("install:")) || action.startsWith(QLatin1String("uninstall:"))
        || action == QLatin1String("update") || action == QLatin1String("installBatch")
        || action == QLatin1String("uninstallBatch")) {
        m_log->info(tr("Done: %1").arg(action));
        startNextAction();
    }
}

void SdkManager::installCmdlineTools()
{
    const QUrl url(m_settings->cmdlineToolsUrl());
    if (!url.isValid()) {
        m_log->error(tr("Invalid command-line tools URL."));
        return;
    }
    m_downloadFilePath = QDir::temp().filePath(QStringLiteral("kryu-cmdline-tools.zip"));
    QFile::remove(m_downloadFilePath);
    auto *file = new QFile(m_downloadFilePath);
    if (!file->open(QIODevice::WriteOnly)) {
        m_log->error(tr("Cannot write %1").arg(m_downloadFilePath));
        delete file;
        return;
    }
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    m_downloadReply = m_network->get(request);
    connect(m_downloadReply, &QNetworkReply::downloadProgress, this,
            &SdkManager::onDownloadProgress);
    connect(m_downloadReply, &QNetworkReply::readyRead, this, [this, file] {
        file->write(m_downloadReply->readAll());
    });
    connect(m_downloadReply, &QNetworkReply::finished, this, [this, file] {
        file->close();
        delete file;
        onDownloadFinished();
    });
    m_log->info(tr("Downloading command-line tools from %1 …").arg(url.toString()));
}

void SdkManager::onDownloadProgress(qint64 received, qint64 total)
{
    const int progress = total > 0 ? int(received * 100 / total) : -1;
    if (progress != m_downloadProgress) {
        m_downloadProgress = progress;
        emit downloadProgressChanged();
    }
}

void SdkManager::onDownloadFinished()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    const bool ok = reply && reply->error() == QNetworkReply::NoError
                    && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200;
    if (reply)
        reply->deleteLater();
    m_downloadReply = nullptr;
    m_downloadProgress = -1;
    emit downloadProgressChanged();

    if (!ok) {
        m_log->error(tr("Download failed."));
        QFile::remove(m_downloadFilePath);
        return;
    }

    const QString sdk = m_settings->sdkPath();
    m_extractingTools = true;
    m_log->info(tr("Extracting command-line tools into %1 …").arg(sdk));

#ifdef Q_OS_WIN
    // PowerShell Expand-Archive; the zip contains a top-level "cmdline-tools" dir.
    const QString psQuote = [](const QString &v) {
        return QLatin1Char('\'') + v + QLatin1Char('\'');
    };
    const QString zip = psQuote(m_downloadFilePath);
    const QString target = psQuote(sdk + QStringLiteral("\\cmdline-tools"));
    const QString script = QStringLiteral(
        "$ErrorActionPreference='Stop'; "
        "$tmp = Join-Path $env:TEMP ('kryu-' + [guid]::NewGuid().ToString('N')); "
        "Expand-Archive -LiteralPath %1 -DestinationPath $tmp -Force; "
        "New-Item -ItemType Directory -Force -Path %2 | Out-Null; "
        "$latest = Join-Path %2 'latest'; "
        "if (Test-Path $latest) { Remove-Item -Recurse -Force $latest }; "
        "Move-Item (Join-Path $tmp 'cmdline-tools') $latest; "
        "Remove-Item -Recurse -Force $tmp; "
        "Write-Output 'KRYU_TOOLS_OK'").arg(zip, target);
    m_runner->run(QStringLiteral("powershell"),
                  {QStringLiteral("-NoProfile"), QStringLiteral("-ExecutionPolicy"),
                   QStringLiteral("Bypass"), QStringLiteral("-Command"), script});
#else
    const QString zip = shellQuote(m_downloadFilePath);
    const QString target = shellQuote(sdk + QStringLiteral("/cmdline-tools"));
    m_runner->runShell(QStringLiteral(
        "set -e; tmp=$(mktemp -d); "
        "unzip -q -o %1 -d \"$tmp\"; "
        "mkdir -p %2; "
        "rm -rf %2/latest; "
        "mv \"$tmp/cmdline-tools\" %2/latest; "
        "rm -rf \"$tmp\"; "
        "echo KRYU_TOOLS_OK").arg(zip, target));
#endif
}
