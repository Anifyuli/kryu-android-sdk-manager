#include "sdkmanager.h"

#include "appsettings.h"
#include "commandrunner.h"
#include "javaruntime.h"
#include "logmodel.h"

#include <algorithm>

#include <QDir>
#include <QHash>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QCoreApplication>
#include <QDirIterator>
#include <QSysInfo>
#include <QSet>
#include <QThreadPool>
#include <QVersionNumber>
#include <QXmlStreamReader>

static const QString kLogSource = QStringLiteral("sdk"); // Logs page source

SdkManager::SdkManager(AppSettings *settings, CommandRunner *runner, LogModel *log,
                       QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_runner(runner)
    , m_log(log)
    , m_network(new QNetworkAccessManager(this))
{
    connect(m_runner, &CommandRunner::commandFinished, this, &SdkManager::onRunnerFinished);
    // Another Java (chosen, or Kryu's JBR just downloaded): list again if
    // the last try failed.
    connect(m_settings, &AppSettings::javaChanged, this, [this] {
        if (!m_listError.isEmpty())
            refresh();
    });
    connect(m_runner, &CommandRunner::outputReceived, this, &SdkManager::onRunnerOutput);
    connect(m_runner, &CommandRunner::busyChanged, this, &SdkManager::busyChanged);
    // SDK location or tools source changed: the old package list is stale.
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(600);
    connect(&m_refreshTimer, &QTimer::timeout, this, &SdkManager::refresh);
    auto onSourceChanged = [this] {
        m_parsedInstalled.clear();
        m_parsedAvailable.clear();
        m_parsedUpdates.clear();
        emit sdkPathChanged();
        emit statusChanged();
        emit packagesChanged();
        m_refreshTimer.start();
    };
    connect(m_settings, &AppSettings::sdkPathChanged, this, onSourceChanged);
    connect(m_settings, &AppSettings::toolsSourceChanged, this, onSourceChanged);
    connect(m_settings, &AppSettings::channelChanged, this, [this] { m_refreshTimer.start(); });
    connect(this, &SdkManager::packagesChanged, this, [this] {
        if (m_sizesFetched)
            measureInstalled();
    });
}

void SdkManager::loadSizes()
{
    if (m_sizesFetched)
        return;
    m_sizesFetched = true;
    fetchDownloadSizes();
    measureInstalled();
}

// Each repository XML lists <remotePackage path="..."> with one <archive> per
// host; the archive for this OS/CPU (or a host-independent one) gives the size.
// Stable revisions (channel-0) win over previews of the same path.
void SdkManager::fetchDownloadSizes()
{
#if defined(Q_OS_WIN)
    const QString os = QStringLiteral("windows");
#elif defined(Q_OS_MACOS)
    const QString os = QStringLiteral("macosx");
#else
    const QString os = QStringLiteral("linux");
#endif
    const QString arch = QSysInfo::currentCpuArchitecture().contains(QLatin1String("arm"))
                             ? QStringLiteral("aarch64") : QStringLiteral("x64");
    for (const QVariant &site : defaultSites()) {
        QNetworkReply *reply = m_network->get(QNetworkRequest(QUrl(site.toMap().value(QStringLiteral("url")).toString())));
        connect(reply, &QNetworkReply::finished, this, [this, reply, os, arch] {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError)
                return; // sizes are a nicety: no size shown
            QXmlStreamReader xml(reply);
            QString path, hostOs, hostArch, channel;
            qint64 size = -1, best = -1;
            bool inComplete = false;
            QSet<QString> stablePaths;
            while (!xml.atEnd()) {
                xml.readNext();
                const auto name = xml.name();
                if (xml.isStartElement()) {
                    if (name == QLatin1String("remotePackage")) {
                        path = xml.attributes().value(QLatin1String("path")).toString();
                        channel.clear();
                        best = -1;
                    } else if (name == QLatin1String("channelRef")) {
                        channel = xml.attributes().value(QLatin1String("ref")).toString();
                    } else if (name == QLatin1String("archive")) {
                        hostOs.clear(); hostArch.clear(); size = -1;
                    } else if (name == QLatin1String("host-os")) {
                        hostOs = xml.readElementText();
                    } else if (name == QLatin1String("host-arch")) {
                        hostArch = xml.readElementText();
                    } else if (name == QLatin1String("complete")) {
                        inComplete = true;
                    } else if (name == QLatin1String("size") && inComplete) {
                        size = xml.readElementText().toLongLong();
                    }
                } else if (xml.isEndElement()) {
                    if (name == QLatin1String("complete")) {
                        inComplete = false;
                    } else if (name == QLatin1String("archive")) {
                        if (size > 0 && (hostOs.isEmpty() || hostOs == os) && (hostArch.isEmpty() || hostArch == arch))
                            best = size;
                    } else if (name == QLatin1String("remotePackage") && best > 0) {
                        const bool stable = channel.isEmpty() || channel == QLatin1String("channel-0");
                        if (!stablePaths.contains(path) && (stable || !m_downloadSizes.contains(path)))
                            m_downloadSizes.insert(path, double(best));
                        if (stable)
                            stablePaths.insert(path);
                    }
                }
            }
            emit sizesChanged();
        });
    }
}

// Disk use of each installed package folder, summed off the GUI thread.
void SdkManager::measureInstalled()
{
    QHash<QString, QString> folders;
    const QDir sdk(sdkPath()); // sdkmanager prints locations relative to the SDK
    // The Android CLI lists no location: a package lives at its path.
    for (const SdkPackage &p : m_parsedInstalled)
        folders.insert(QString(p.path).replace(QLatin1Char('/'), QLatin1Char(';')),
                       sdk.absoluteFilePath(p.location.isEmpty() ? QString(p.path).replace(QLatin1Char(';'), QLatin1Char('/'))
                                                                 : p.location));
    if (folders.isEmpty())
        return;
    QPointer<SdkManager> self(this);
    QThreadPool::globalInstance()->start([self, folders] {
        QVariantMap sizes;
        for (auto it = folders.cbegin(); it != folders.cend(); ++it) {
            qint64 total = 0;
            QDirIterator dir(it.value(), QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories);
            while (dir.hasNext())
                total += dir.nextFileInfo().size();
            sizes.insert(it.key(), double(total));
        }
        QMetaObject::invokeMethod(qApp, [self, sizes] {
            if (self) {
                self->m_diskSizes = sizes;
                emit self->sizesChanged();
            }
        });
    });
}

// The SDK's programs (the `android` CLI behind sdkmanager, adb, the emulator)
// are built for the usual Linux loader path, which NixOS doesn't have.
QString SdkManager::missingLoaderHint() const
{
#ifdef Q_OS_LINUX
    const QString loader = QSysInfo::currentCpuArchitecture() == QLatin1String("arm64")
        ? QStringLiteral("/lib/ld-linux-aarch64.so.1") : QStringLiteral("/lib64/ld-linux-x86-64.so.2");
    if (!QFile::exists(loader))
        return tr("This system has no %1, which the SDK's prebuilt programs (sdkmanager, adb, the emulator) need. "
                  "On NixOS, set programs.nix-ld.enable = true; and log in again.").arg(loader);
#endif
    return {};
}

bool SdkManager::usesAndroidCli() const
{
    // The new wrapper is a shell script that forwards to `android sdk`.
    const QString path = sdkmanagerPath();
    if (path.isEmpty()) // no command-line tools yet
        return false;
    QFile script(path);
    if (!script.open(QIODevice::ReadOnly))
        return false;
    return script.read(64 * 1024).contains("run_android_cli");
}

QVariantList SdkManager::defaultSites() const
{
    const QString base = QStringLiteral("https://dl.google.com/android/repository/");
    const QList<QPair<QString, QString>> sites = {
        {tr("Android Repository"), QStringLiteral("repository2-3.xml")},
        {tr("Google Add-ons"), QStringLiteral("addon2-3.xml")},
        {tr("Android System Images"), QStringLiteral("sys-img/android/sys-img2-3.xml")},
        {tr("Google APIs System Images"), QStringLiteral("sys-img/google_apis/sys-img2-3.xml")},
        {tr("Google Play System Images"), QStringLiteral("sys-img/google_apis_playstore/sys-img2-3.xml")},
        {tr("Android TV System Images"), QStringLiteral("sys-img/android-tv/sys-img2-3.xml")},
        {tr("Wear OS System Images"), QStringLiteral("sys-img/android-wear/sys-img2-3.xml")},
        {tr("Android Automotive System Images"), QStringLiteral("sys-img/android-automotive/sys-img2-3.xml")},
    };
    QVariantList list;
    for (const auto &s : sites)
        list.append(QVariantMap{{"name", s.first}, {"url", base + s.second}});
    return list;
}

QString SdkManager::repositoriesCfgPath() const
{
    const QString userHome = qEnvironmentVariable("ANDROID_USER_HOME");
    return (userHome.isEmpty() ? QDir::homePath() + QStringLiteral("/.android") : userHome)
           + QStringLiteral("/repositories.cfg");
}

namespace {
// repositories.cfg is a Java .properties file: escape/unescape \, :, =, #, !
QString propEscape(const QString &v)
{
    QString out;
    for (const QChar c : v) {
        if (c == QLatin1Char('\\') || c == QLatin1Char(':') || c == QLatin1Char('=')
            || c == QLatin1Char('#') || c == QLatin1Char('!'))
            out += QLatin1Char('\\');
        out += c;
    }
    return out;
}

QString propUnescape(const QString &v)
{
    QString out;
    for (int i = 0; i < v.size(); ++i) {
        if (v.at(i) == QLatin1Char('\\') && i + 1 < v.size())
            ++i;
        out += v.at(i);
    }
    return out;
}
} // namespace

QVariantList SdkManager::userSites() const
{
    QFile file(repositoriesCfgPath());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    QHash<QString, QString> props;
    for (const QString &raw : QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')) || line.startsWith(QLatin1Char('!')))
            continue;
        // First unescaped '=' or ':' separates key and value.
        int sep = -1;
        for (int i = 0; i < line.size(); ++i) {
            if (line.at(i) == QLatin1Char('\\')) { ++i; continue; }
            if (line.at(i) == QLatin1Char('=') || line.at(i) == QLatin1Char(':')) { sep = i; break; }
        }
        if (sep > 0)
            props.insert(line.left(sep).trimmed(), propUnescape(line.mid(sep + 1).trimmed()));
    }
    QVariantList list;
    const int count = props.value(QStringLiteral("count")).toInt();
    for (int i = 0; i < count; ++i) {
        const QString idx = QStringLiteral("%1").arg(i, 2, 10, QLatin1Char('0'));
        const QString url = props.value(QStringLiteral("src") + idx);
        if (url.isEmpty())
            continue;
        list.append(QVariantMap{
            {"name", props.value(QStringLiteral("disp") + idx, url)},
            {"url", url},
            {"enabled", props.value(QStringLiteral("enabled") + idx, QStringLiteral("true")) != QLatin1String("false")},
        });
    }
    return list;
}

bool SdkManager::setUserSites(const QVariantList &sites)
{
    QStringList lines = {QStringLiteral("### User Sources for Android SDK Manager"),
                         QStringLiteral("count=%1").arg(sites.size())};
    for (int i = 0; i < sites.size(); ++i) {
        const QVariantMap site = sites.at(i).toMap();
        const QString url = site.value(QStringLiteral("url")).toString().trimmed();
        QString name = site.value(QStringLiteral("name")).toString().trimmed();
        const QUrl parsed(url, QUrl::StrictMode);
        if (!parsed.isValid() || (parsed.scheme() != QLatin1String("https") && parsed.scheme() != QLatin1String("http"))
            || parsed.host().isEmpty() || url.contains(QLatin1Char('\n'))) {
            m_log->error(kLogSource, tr("Invalid update site URL: %1").arg(url));
            return false;
        }
        name.remove(QLatin1Char('\n')).remove(QLatin1Char('\r'));
        const QString idx = QStringLiteral("%1").arg(i, 2, 10, QLatin1Char('0'));
        lines << QStringLiteral("disp%1=%2").arg(idx, propEscape(name.isEmpty() ? url : name))
              << QStringLiteral("enabled%1=%2").arg(idx, site.value(QStringLiteral("enabled"), true).toBool()
                                                              ? QStringLiteral("true") : QStringLiteral("false"))
              << QStringLiteral("src%1=%2").arg(idx, propEscape(url));
    }
    const QString path = repositoriesCfgPath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)
        || file.write((lines.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8()) < 0) {
        m_log->error(kLogSource, tr("Cannot write %1").arg(path));
        return false;
    }
    file.close();
    m_log->info(kLogSource, tr("Saved %1 update site(s) to %2").arg(sites.size()).arg(path));
    emit sitesChanged();
    m_refreshTimer.start();
    return true;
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
#ifdef Q_OS_WIN
    const QString exe = QStringLiteral("sdkmanager.bat");
#else
    const QString exe = QStringLiteral("sdkmanager");
#endif
    const QString sdk = m_settings->sdkPath();
    // Try common layouts (newest first, then legacy).
    const QStringList candidates = {
        sdk + QStringLiteral("/cmdline-tools/latest/bin/") + exe, // Android Studio's copy
        sdk + QStringLiteral("/cmdline-tools/kryu/bin/") + exe,   // installed by Kryu
        sdk + QStringLiteral("/cmdline-tools/bin/") + exe,
        sdk + QStringLiteral("/tools/bin/") + exe,
    };
    for (const QString &candidate : candidates) {
        if (QFileInfo::exists(candidate))
            return candidate;
    }
    // Also check any cmdline-tools/*/bin/sdkmanager (versioned dirs).
    const QDir cmdlineDir(sdk + QStringLiteral("/cmdline-tools"));
    if (cmdlineDir.exists()) {
        QStringList versions = cmdlineDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        // Prefer "latest", then lexicographically descending (newer versions).
        versions.removeAll(QStringLiteral("latest"));
        std::sort(versions.begin(), versions.end(), std::greater<QString>());
        versions.prepend(QStringLiteral("latest"));
        for (const QString &ver : versions) {
            const QString candidate = cmdlineDir.absoluteFilePath(ver) + QStringLiteral("/bin/") + exe;
            if (QFileInfo::exists(candidate))
                return candidate;
        }
    }
    // Last resort: PATH.
    const QString sys = QStandardPaths::findExecutable(exe);
    return sys;
}

bool SdkManager::cmdlineToolsInstalled() const
{
    return !sdkmanagerPath().isEmpty();
}

bool SdkManager::licensesAccepted() const
{
    // sdkmanager --licenses writes one hash file per accepted license.
    return QFileInfo::exists(m_settings->sdkPath()
                             + QStringLiteral("/licenses/android-sdk-license"));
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
    if (QFileInfo::exists(exe))
        return exe;
    const QString sys = QStandardPaths::findExecutable(QStringLiteral("emulator"));
    return sys;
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
        m_log->info(kLogSource, tr("Command-line tools not installed yet."));
        return;
    }
    // Several pages trigger refresh() on completion; if a list refresh is
    // already running or queued, don't stack duplicates.
    if (m_pendingAction == QLatin1String("list"))
        return;
    for (const QVariant &item : m_actionQueue) {
        if (item.toMap().value(QStringLiteral("action")).toString()
            == QLatin1String("list"))
            return;
    }
    // If a command is already running, queue the list refresh instead of
    // firing into a busy runner.
    if (m_runner->busy() || !m_pendingAction.isEmpty()) {
        enqueueAction(QStringLiteral("list"), {QStringLiteral("--list")}, false);
        return;
    }
    m_pendingAction = QStringLiteral("list");
    runSdkmanager({QStringLiteral("--list")});
}

void SdkManager::install(const QString &path)
{
    if (path.isEmpty())
        return;
    m_log->info(kLogSource, tr("Installing %1 …").arg(path));
    enqueueAction(QStringLiteral("install:%1").arg(path), {path}, true);
}

void SdkManager::uninstall(const QString &path)
{
    if (path.isEmpty())
        return;
    m_log->info(kLogSource, tr("Uninstalling %1 …").arg(path));
    enqueueAction(QStringLiteral("uninstall:%1").arg(path),
                  {QStringLiteral("--uninstall"), path}, false);
}

void SdkManager::installMany(const QStringList &paths)
{
    if (paths.isEmpty())
        return;
    m_log->info(kLogSource, titleFor(QStringLiteral("installBatch"), paths) + QStringLiteral(" …"));
    enqueueAction(QStringLiteral("installBatch"), paths, true);
}

void SdkManager::uninstallMany(const QStringList &paths)
{
    if (paths.isEmpty())
        return;
    m_log->info(kLogSource, titleFor(QStringLiteral("uninstallBatch"), paths) + QStringLiteral(" …"));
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
        emit taskChanged(); // queuedTasks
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
    m_log->info(kLogSource, tr("Checking for SDK updates …"));
    enqueueAction(QStringLiteral("update"), {QStringLiteral("--update")}, true);
}

void SdkManager::acceptLicenses()
{
    m_log->info(kLogSource, tr("Accepting SDK licenses …"));
    // Empty done-action: the license step is the whole job.
    enqueueAction(QString(), {}, true);
}

void SdkManager::runSdkmanager(const QStringList &arguments, bool autoAcceptLicenses)
{
    const QString tool = sdkmanagerPath();
    if (tool.isEmpty()) {
        m_log->error(kLogSource, tr("sdkmanager not found. Install the command-line tools first."));
        m_pendingAction.clear();
        m_actionQueue.clear();
        setTask({});
        return;
    }
    m_autoAcceptLicenses = autoAcceptLicenses;
    m_pendingOutput.clear();
    if (m_pendingAction == QLatin1String("licenses"))
        setTask(titleFor(m_doneAction, m_nextArgs), tr("Accepting licenses …"));
    else
        setTask(titleFor(m_pendingAction, arguments));
    QStringList args = arguments;
    if (m_settings->channel() > 0 && !args.contains(QStringLiteral("--licenses")))
        args << QStringLiteral("--channel=%1").arg(m_settings->channel());
    m_runner->run(tool, args, m_settings->sdkPath());
}

void SdkManager::setTask(const QString &title, const QString &detail, int progress)
{
    if (title == m_taskTitle && detail == m_taskDetail && progress == m_taskProgress)
        return;
    m_taskTitle = title;
    m_taskDetail = title.isEmpty() ? QString() : detail;
    m_taskProgress = title.isEmpty() ? -1 : progress;
    emit taskChanged();
}

QString SdkManager::titleFor(const QString &action, const QStringList &args) const
{
    QStringList paths = args;
    paths.removeAll(QStringLiteral("--uninstall"));
    const auto what = [&](const QString &one, const QString &many) {
        return paths.size() == 1 ? one.arg(paths.first()) : many.arg(paths.size());
    };
    if (action == QLatin1String("list"))
        return tr("Loading the package list");
    if (action.isEmpty() || action == QLatin1String("licenses"))
        return tr("Accepting SDK licenses");
    if (action == QLatin1String("update"))
        return tr("Updating SDK packages");
    if (action.startsWith(QLatin1String("install:")))
        return tr("Installing %1").arg(action.mid(8));
    if (action.startsWith(QLatin1String("uninstall:")))
        return tr("Removing %1").arg(action.mid(10));
    if (action == QLatin1String("installBatch"))
        return what(tr("Installing %1"), tr("Installing %1 packages"));
    if (action == QLatin1String("uninstallBatch"))
        return what(tr("Removing %1"), tr("Removing %1 packages"));
    return tr("Working on the SDK");
}

void SdkManager::onRunnerOutput(const QString &text)
{
    // sdkmanager redraws "[====    ] 45% Downloading x.zip..." with \r; the
    // newest piece of a chunk is the current state.
    // (--list prints the package table: no detail there.)
    if (!m_taskTitle.isEmpty() && !m_extractingTools && m_pendingAction != QLatin1String("list")) {
        static const QRegularExpression bar(QStringLiteral("^\\[[=\\s]*\\]\\s*"));
        static const QRegularExpression pct(QStringLiteral("(\\d{1,3})%\\s*(.*)$"));
        const QStringList parts = text.split(QRegularExpression(QStringLiteral("[\\r\\n]")), Qt::SkipEmptyParts);
        for (auto it = parts.crbegin(); it != parts.crend(); ++it) {
            QString line = it->trimmed();
            line.remove(bar);
            if (line.isEmpty())
                continue;
            const auto m = pct.match(line);
            if (m.hasMatch()) {
                const QString what = m.captured(2).trimmed();
                setTask(m_taskTitle, what.isEmpty() ? m_taskDetail : what, qBound(0, m.captured(1).toInt(), 100));
            } else if (!line.contains(QLatin1String("(y/N)"), Qt::CaseInsensitive)
                       && !line.startsWith(QLatin1String("Warning"))) {
                setTask(m_taskTitle, line.left(160), m_taskProgress);
            }
            break;
        }
    }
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

bool looksLikePackagePath(const QString &path)
{
    // Package ids look like "platform-tools", "platforms;android-34" or
    // "system-images/android-34/google_apis/x86_64" — no whitespace.
    if (path.isEmpty() || path.contains(QLatin1Char(' ')))
        return false;
    return path.contains(QLatin1Char(';')) || path.contains(QLatin1Char('/'))
           || path == QLatin1String("platform-tools") || path == QLatin1String("emulator");
}

bool looksLikeVersion(const QString &version)
{
    if (version.isEmpty())
        return false;
    if (version == QLatin1String("unknown"))
        return true;
    return version.at(0).isDigit();
}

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

// New "Android CLI" sdkmanager prints whitespace-aligned columns instead of
// pipes: "  path/pkg    1.2.3    Description words". Update candidates in the
// installed section show "unknown    ->    4.0.0    Description".
SdkPackage parseColumnLine(const QString &line, bool *isUpdate = nullptr)
{
    if (isUpdate)
        *isUpdate = false;
    // Columns are separated by runs of 2+ spaces.
    const QStringList fields = line.split(QRegularExpression(QStringLiteral("\\s{2,}")),
                                          Qt::SkipEmptyParts);
    if (fields.size() < 3 || !looksLikePackagePath(fields.at(0)))
        return {};
    if (!looksLikeVersion(fields.at(1)))
        return {};

    SdkPackage pkg;
    pkg.path = fields.at(0);
    int descIndex = 2;
    if (fields.at(1) == QLatin1String("unknown") && fields.size() > 3
        && fields.at(2) == QLatin1String("->")) {
        // "unknown -> <new version>" means an update is available.
        if (isUpdate)
            *isUpdate = true;
        pkg.version = fields.at(3);
        descIndex = 4;
    } else {
        pkg.version = fields.at(1);
    }
    pkg.description = fields.mid(descIndex).join(QLatin1Char(' ')).trimmed();
    return pkg;
}

bool isPackageLine(const QString &line)
{
    const QString trimmed = line.trimmed();
    if (trimmed.isEmpty())
        return false;
    if (!line.startsWith(QLatin1Char(' ')))
        return false;
    if (trimmed.contains(QLatin1Char('|'))) {
        if (trimmed.startsWith(QLatin1String("Path"), Qt::CaseInsensitive))
            return false;
        if (trimmed.startsWith(QLatin1String("---")))
            return false;
        const QString path = trimmed.section(QLatin1Char('|'), 0, 0).trimmed();
        return looksLikePackagePath(path);
    }
    // Column format: delegate validation to parseColumnLine via a probe.
    return !parseColumnLine(line).path.isEmpty();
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
        bool columnUpdate = false;
        SdkPackage pkg;
        if (raw.trimmed().contains(QLatin1Char('|'))) {
            pkg = parsePackageLine(raw);
        } else {
            pkg = parseColumnLine(raw, &columnUpdate);
        }
        if (pkg.path.isEmpty())
            continue;
        switch (section) {
        case Section::Installed:
            if (columnUpdate) {
                // Installed copy has an unknown version; record the available
                // update separately so the UI can offer it.
                SdkPackage upd = pkg;
                upd.version = pkg.version;
                m_parsedUpdates.append(upd);
                pkg.version.clear();
            }
            m_parsedInstalled.append(pkg);
            break;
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
    const QString finishedTitle = m_taskTitle;
    setTask({}); // the next action, if any, sets its own
    if (m_extractingTools) {
        m_extractingTools = false;
        QFile::remove(m_downloadFilePath);
        if (exitCode == 0 && output.contains(QLatin1String("KRYU_TOOLS_OK"))) {
            m_log->info(kLogSource, tr("Command-line tools installed."));
            emit taskFinished(tr("Command-line tools"), true);
            emit statusChanged();
            refresh();
        } else {
            m_log->error(kLogSource, tr("Failed to extract command-line tools (exit %1).").arg(exitCode));
            emit taskFinished(tr("Command-line tools"), false);
        }
        return;
    }

    const QString action = m_pendingAction;
    // Clear first: a stale value made refresh()/enqueueAction() think a
    // command was still running, so queued work (incl. the first --list)
    // never started until something else drained the queue.
    m_pendingAction.clear();
    if (action.isEmpty())
        return; // not ours
    m_autoAcceptLicenses = false;
    m_pendingOutput.clear();

    if (action == QLatin1String("list")) {
        if (exitCode == 0) {
            m_listError.clear();
            parsePackageList(output);
            applyParsedPackages();
            m_log->info(kLogSource, tr("Package list refreshed: %1 installed, %2 available.")
                            .arg(m_parsedInstalled.size())
                            .arg(m_parsedAvailable.size()));
        } else {
            // The classic sdkmanager is a Java program: the usual failure is Java itself.
            m_listError = JavaRuntime::problem(output, QStringLiteral("sdkmanager"));
            if (m_listError.isEmpty())
                m_listError = tr("sdkmanager --list failed (exit %1). Its output is in Logs.").arg(exitCode);
                if (const QString hint = missingLoaderHint(); !hint.isEmpty())
                    m_listError += QLatin1Char(' ') + hint;
            m_log->error(kLogSource, m_listError);
            const QString tail = output.trimmed().right(1500);
            if (!tail.isEmpty())
                m_log->error(kLogSource, tail);
            emit statusChanged();
        }
        // A queued refresh may sit behind real actions; keep the queue moving
        // (startNextAction only runs when the queue is non-empty to avoid a
        // refresh loop — refresh() itself re-lists when idle).
        if (!m_actionQueue.isEmpty())
            startNextAction();
        return;
    }

    // License step finished — run the queued real action.
    if (action == QLatin1String("licenses"))
        emit statusChanged();
    if (action == QLatin1String("licenses") && !m_doneAction.isEmpty()) {
        if (exitCode != 0) {
            m_log->error(kLogSource, tr("License acceptance failed (exit %1).").arg(exitCode));
            emit taskFinished(finishedTitle, false);
            m_doneAction.clear();
            m_nextArgs.clear();
            startNextAction();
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
        m_log->error(kLogSource, tr("Failed (exit %1): %2").arg(exitCode).arg(finishedTitle));
        if (const QString hint = missingLoaderHint(); !hint.isEmpty())
            m_log->error(kLogSource, hint);
        emit taskFinished(finishedTitle, false);
        startNextAction();
        return;
    }

    if (action == QLatin1String("licenses")) {
        m_log->info(kLogSource, tr("Licenses accepted."));
        emit taskFinished(finishedTitle, true);
        startNextAction();
        return;
    }

    if (action.startsWith(QLatin1String("install:")) || action.startsWith(QLatin1String("uninstall:"))
        || action == QLatin1String("update") || action == QLatin1String("installBatch")
        || action == QLatin1String("uninstallBatch")) {
        m_log->info(kLogSource, tr("Done: %1").arg(finishedTitle));
        emit taskFinished(finishedTitle, true);
        startNextAction();
    }
}

void SdkManager::installCmdlineTools()
{
    if (m_settings->cmdlineToolsSource() != QLatin1String("latest")) {
        const QUrl url(m_settings->cmdlineToolsUrl());
        if (!url.isValid()) {
            m_log->error(kLogSource, tr("Invalid command-line tools URL."));
            return;
        }
        downloadCmdlineTools(url);
        return;
    }
    // Like Android Studio: the cmdline-tools;latest archive for this system,
    // from Google's SDK repository.
    m_downloadProgress = 0; // busy while looking it up
    emit downloadProgressChanged();
    setTask(tr("Looking up the latest command-line tools"), QString(), -1);
    QNetworkRequest request(QUrl(QStringLiteral("https://dl.google.com/android/repository/repository2-3.xml")));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const QString xml = QString::fromUtf8(reply->readAll());
        const int at = xml.indexOf(QStringLiteral("<remotePackage path=\"cmdline-tools;latest\">"));
        const QString package = at < 0 ? QString() : xml.mid(at, xml.indexOf(QStringLiteral("</remotePackage>"), at) - at);
#if defined(Q_OS_WIN)
        const QString os = QStringLiteral("windows");
#elif defined(Q_OS_MACOS)
        const QString os = QStringLiteral("macosx");
#else
        const QString os = QStringLiteral("linux");
#endif
        // Each <archive>: a <url> file name and its <host-os>; macOS has one
        // per CPU since 22.0 (mac_arm64 / mac_x86_64), older ones one for both.
        QString file, fallback;
        static const QRegularExpression archiveRe(QStringLiteral("<archive>(.*?)</archive>"),
                                                  QRegularExpression::DotMatchesEverythingOption);
        for (auto it = archiveRe.globalMatch(package); it.hasNext();) {
            const QString a = it.next().captured(1);
            if (!a.contains(QStringLiteral("<host-os>%1</host-os>").arg(os)))
                continue;
            const QString name = QRegularExpression(QStringLiteral("<url>([^<]+)</url>")).match(a).captured(1);
            const bool arm = name.contains(QLatin1String("arm64")), intel = name.contains(QLatin1String("x86_64"));
            if (!arm && !intel)
                fallback = name;
            else if (arm == (QSysInfo::currentCpuArchitecture() == QLatin1String("arm64")))
                file = name;
        }
        if (file.isEmpty())
            file = fallback;
        if (reply->error() != QNetworkReply::NoError || file.isEmpty()) {
            m_downloadProgress = -1;
            emit downloadProgressChanged();
            setTask({});
            m_log->error(kLogSource, tr("Could not find the latest command-line tools in Google's repository (%1). "
                                        "Settings › Command-line Tools can use a download URL instead.")
                                         .arg(reply->error() != QNetworkReply::NoError ? reply->errorString()
                                                                                       : tr("no package for this system")));
            emit taskFinished(tr("Command-line tools"), false);
            return;
        }
        downloadCmdlineTools(QUrl(QStringLiteral("https://dl.google.com/android/repository/") + file));
    });
}

void SdkManager::downloadCmdlineTools(const QUrl &url)
{
    // Busy from now until onDownloadFinished, also before the first bytes
    // (the app's Download button and `kryu sdk setup` wait on this).
    m_downloadProgress = 0;
    emit downloadProgressChanged();
    m_downloadFilePath = QDir::temp().filePath(QStringLiteral("kryu-cmdline-tools.zip"));
    QFile::remove(m_downloadFilePath);
    auto *file = new QFile(m_downloadFilePath);
    if (!file->open(QIODevice::WriteOnly)) {
        m_log->error(kLogSource, tr("Cannot write %1").arg(m_downloadFilePath));
        delete file;
        m_downloadProgress = -1;
        emit downloadProgressChanged();
        setTask({});
        return;
    }
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    // dl.google.com gzips the zip for clients that take gzip (Qt asks by
    // default): Qt then unpacks it on the fly with no known total, and the
    // progress stayed at 0% until the end.
    request.setRawHeader("Accept-Encoding", "identity");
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
    m_log->info(kLogSource, tr("Downloading command-line tools from %1 …").arg(url.toString()));
    setTask(tr("Downloading the command-line tools"), url.fileName(), 0);
}

void SdkManager::onDownloadProgress(qint64 received, qint64 total)
{
    // -1 means "not downloading": while it runs, an unknown size counts as 0
    // (the task line shows no percentage then).
    const int progress = total > 0 ? int(received * 100 / total) : 0;
    if (progress != m_downloadProgress) {
        m_downloadProgress = progress;
        emit downloadProgressChanged();
        setTask(m_taskTitle, tr("%1 of %2 MB").arg(received / 1048576).arg(total / 1048576), total > 0 ? progress : -1);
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
        m_log->error(kLogSource, tr("Download failed."));
        QFile::remove(m_downloadFilePath);
        setTask({});
        emit taskFinished(tr("Command-line tools"), false);
        return;
    }

    // Kryu's own copy goes to cmdline-tools/kryu. Never touch
    // cmdline-tools/latest: that is Android Studio's package (it has a
    // package.xml); replacing or pre-creating it breaks Studio's SDK Manager.
    const QString sdk = m_settings->sdkPath();
    m_extractingTools = true;
    m_log->info(kLogSource, tr("Extracting command-line tools into %1 …").arg(sdk));
    setTask(tr("Extracting the command-line tools"), sdk);

#ifdef Q_OS_WIN
    // PowerShell Expand-Archive; the zip contains a top-level "cmdline-tools" dir.
    // Single-quoted PowerShell literal: a quote inside is doubled.
    const auto psQuote = [](QString v) {
        return QLatin1Char('\'') + v.replace(QLatin1Char('\''), QStringLiteral("''")) + QLatin1Char('\'');
    };
    const QString zip = psQuote(m_downloadFilePath);
    const QString target = psQuote(sdk + QStringLiteral("\\cmdline-tools"));
    const QString script = QStringLiteral(
        "$ErrorActionPreference='Stop'; "
        "$tmp = Join-Path $env:TEMP ('kryu-' + [guid]::NewGuid().ToString('N')); "
        "Expand-Archive -LiteralPath %1 -DestinationPath $tmp -Force; "
        "New-Item -ItemType Directory -Force -Path %2 | Out-Null; "
        "$own = Join-Path %2 'kryu'; "
        "if (Test-Path $own) { Remove-Item -Recurse -Force $own }; "
        "Move-Item (Join-Path $tmp 'cmdline-tools') $own; "
        "Remove-Item -Recurse -Force $tmp; "
        "Write-Output 'KRYU_TOOLS_OK'").arg(zip, target);
    m_runner->run(QStringLiteral("powershell"),
                  {QStringLiteral("-NoProfile"), QStringLiteral("-ExecutionPolicy"),
                   QStringLiteral("Bypass"), QStringLiteral("-Command"), script});
#else
    const QString zip = shellQuote(m_downloadFilePath);
    const QString target = shellQuote(sdk + QStringLiteral("/cmdline-tools"));
    // unzip isn't everywhere (NixOS): else bsdtar, Python or the JDK's jar
    // (sdkmanager needs Java anyway). The last two drop the executable bits.
    m_runner->runShell(QStringLiteral(
        "set -e; tmp=$(mktemp -d); "
        "if command -v unzip >/dev/null; then unzip -q -o %1 -d \"$tmp\"; "
        "elif command -v bsdtar >/dev/null; then bsdtar -xf %1 -C \"$tmp\"; "
        "elif command -v python3 >/dev/null; then python3 -m zipfile -e %1 \"$tmp\"; "
        "elif command -v jar >/dev/null || [ -x \"$JAVA_HOME/bin/jar\" ]; then "
        "  (cd \"$tmp\" && \"$(command -v jar || echo \"$JAVA_HOME/bin/jar\")\" xf %1); "
        "else echo 'Extracting needs unzip, bsdtar, python3 or a JDK (jar): none was found.' >&2; exit 1; fi; "
        "chmod +x \"$tmp\"/cmdline-tools/bin/*; "
        "mkdir -p %2; "
        "rm -rf %2/kryu; "
        "mv \"$tmp/cmdline-tools\" %2/kryu; "
        "rm -rf \"$tmp\"; "
        "echo KRYU_TOOLS_OK").arg(zip, target));
#endif
}

// ---- SDK cleaner ----

QVariantList SdkManager::cleanupCandidatesFor(const QStringList &installed, const QStringList &usedImages)
{
    // image.sysdir.1 is "system-images/android-34/google_apis/x86_64/".
    QSet<QString> used;
    for (QString dir : usedImages) {
        dir.replace(QLatin1Char('\\'), QLatin1Char('/'));
        while (dir.endsWith(QLatin1Char('/')))
            dir.chop(1);
        const int at = dir.indexOf(QLatin1String("system-images/"));
        if (at >= 0)
            used.insert(dir.mid(at).replace(QLatin1Char('/'), QLatin1Char(';')));
    }
    QVariantList out;
    QHash<QString, QList<QPair<QVersionNumber, QString>>> families; // "build-tools" -> versions
    for (const QString &path : installed) {
        if (path.startsWith(QLatin1String("system-images;"))) {
            if (!used.contains(path))
                out.append(QVariantMap{{"path", path}, {"kind", "image"}});
            continue;
        }
        const QString family = path.section(QLatin1Char(';'), 0, 0);
        if (family == QLatin1String("build-tools") || family == QLatin1String("ndk") || family == QLatin1String("cmake"))
            families[family].append({QVersionNumber::fromString(path.section(QLatin1Char(';'), 1)), path});
    }
    // "-rc1", "-beta2", "-alpha", a "preview" suffix: not stable.
    static const QRegularExpression preview(QStringLiteral("(rc|alpha|beta|preview)"), QRegularExpression::CaseInsensitiveOption);
    for (auto it = families.cbegin(); it != families.cend(); ++it) {
        QVersionNumber newestStable;
        QString newestStablePath;
        for (const auto &v : it.value())
            if (!preview.match(v.second.section(QLatin1Char(';'), 1)).hasMatch() && v.first > newestStable) {
                newestStable = v.first;
                newestStablePath = v.second;
            }
        if (newestStablePath.isEmpty())
            continue; // only previews: keep them
        for (const auto &v : it.value())
            if (v.first < newestStable)
                out.append(QVariantMap{{"path", v.second}, {"kind", "older"},
                                       {"newer", newestStablePath.section(QLatin1Char(';'), 1)}});
    }
    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("path")).toString() < b.toMap().value(QStringLiteral("path")).toString();
    });
    return out;
}

QVariantList SdkManager::cleanupCandidates(const QStringList &usedImages) const
{
    QStringList installed;
    for (const SdkPackage &p : m_parsedInstalled)
        installed.append(QString(p.path).replace(QLatin1Char('/'), QLatin1Char(';')));
    return cleanupCandidatesFor(installed, usedImages);
}
