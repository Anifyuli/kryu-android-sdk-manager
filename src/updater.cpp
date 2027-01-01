#include "updater.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QSysInfo>
#include <QVersionNumber>

#include <initializer_list>

namespace {
const char kLatestPage[] = "https://github.com/Anifyuli/kryu-android-sdk-manager/releases/latest";
const char kReleaseApi[] = "https://api.github.com/repos/Anifyuli/kryu-android-sdk-manager/releases/tags/";
const char kPackage[] = "kryu-android-sdk-manager";
const char kRawChangelog[] = "https://raw.githubusercontent.com/Anifyuli/kryu-android-sdk-manager/%1/CHANGELOG.md";

// /etc/os-release as key -> value (quotes removed).
QHash<QString, QString> osRelease()
{
    QHash<QString, QString> v;
    for (const char *path : {"/etc/os-release", "/usr/lib/os-release"}) {
        QFile f(QString::fromLatin1(path));
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        while (!f.atEnd()) {
            const QString line = QString::fromUtf8(f.readLine()).trimmed();
            const int eq = line.indexOf(QLatin1Char('='));
            if (eq > 0)
                v.insert(line.left(eq), line.mid(eq + 1).remove(QLatin1Char('"')).remove(QLatin1Char('\'')));
        }
        break;
    }
    return v;
}

// How this Linux updates Kryu's package (repository metadata refreshed
// first: a cached copy may not list the new version yet): the command pkexec runs, the one
// shown to type, and the query for the installed version. Empty elsewhere.
struct PackageManager {
    QStringList run, query;
    QString shown;
};
PackageManager packageManager()
{
#ifdef Q_OS_LINUX
    // An AppImage isn't the distribution's package: a new one is downloaded.
    if (qEnvironmentVariableIsSet("APPIMAGE"))
        return {};
    const auto os = osRelease();
    const QStringList family = (os.value(QStringLiteral("ID")) + QLatin1Char(' ') + os.value(QStringLiteral("ID_LIKE")))
                                   .split(QLatin1Char(' '), Qt::SkipEmptyParts);
    const QString pkg = QString::fromLatin1(kPackage);
    auto is = [&family](std::initializer_list<const char *> ids) {
        for (const char *id : ids)
            if (family.contains(QLatin1String(id)))
                return true;
        return false;
    };
    auto have = [](const char *exe) { return !QStandardPaths::findExecutable(QString::fromLatin1(exe)).isEmpty(); };
    const QStringList rpmQuery{QStringLiteral("rpm"), QStringLiteral("-q"), QStringLiteral("--qf"), QStringLiteral("%{VERSION}"), pkg};
    if (is({"suse", "opensuse", "sles"}) && have("zypper"))
        return {{QStringLiteral("sh"), QStringLiteral("-c"),
                 QStringLiteral("zypper --non-interactive refresh && zypper --non-interactive update ") + pkg},
                rpmQuery, QStringLiteral("sudo zypper refresh && sudo zypper update ") + pkg};
    if (is({"fedora", "rhel", "centos"}) && have("dnf"))
        return {{QStringLiteral("dnf"), QStringLiteral("-y"), QStringLiteral("upgrade"), QStringLiteral("--refresh"), pkg},
                rpmQuery, QStringLiteral("sudo dnf upgrade --refresh ") + pkg};
    if (is({"debian", "ubuntu"}) && have("apt-get"))
        return {{QStringLiteral("sh"), QStringLiteral("-c"),
                 QStringLiteral("apt-get update && apt-get install -y --only-upgrade ") + pkg},
                {QStringLiteral("dpkg-query"), QStringLiteral("-W"), QStringLiteral("-f=${Version}"), pkg},
                QStringLiteral("sudo apt update && sudo apt install --only-upgrade ") + pkg};
#endif
    return {};
}

#ifdef Q_OS_WIN
QString psQuote(const QString &s)
{
    return QLatin1Char('\'') + QString(s).replace(QLatin1Char('\''), QStringLiteral("''")) + QLatin1Char('\'');
}
// The .msi installs under Program Files; anything else is the portable .zip.
bool installedFromMsi()
{
    const QString dir = QDir::toNativeSeparators(QCoreApplication::applicationDirPath());
    for (const char *var : {"ProgramFiles", "ProgramW6432", "ProgramFiles(x86)"}) {
        const QString pf = qEnvironmentVariable(var);
        if (!pf.isEmpty() && dir.startsWith(pf, Qt::CaseInsensitive))
            return true;
    }
    return false;
}
#elif defined(Q_OS_MACOS)
QString shQuote(const QString &s)
{
    return QLatin1Char('\'') + QString(s).replace(QLatin1Char('\''), QStringLiteral("'\\''")) + QLatin1Char('\'');
}
#endif

// The release asset this build updates from (names as in release.yml).
QString assetName()
{
#if defined(Q_OS_WIN)
    const QString arch = QSysInfo::buildCpuArchitecture() == QLatin1String("arm64") ? QStringLiteral("arm64")
                                                                                     : QStringLiteral("x64");
    return QStringLiteral("kryu-android-sdk-manager-windows-%1.%2")
        .arg(arch, installedFromMsi() ? QStringLiteral("msi") : QStringLiteral("zip"));
#elif defined(Q_OS_MACOS)
    return QStringLiteral("kryu-android-sdk-manager-macos-universal.dmg");
#else
    return {};
#endif
}
// The "## [version]" section of a Keep a Changelog file, without its heading.
QString changelogSection(const QString &all, const QString &version)
{
    const int from = all.indexOf(QStringLiteral("## [%1]").arg(version));
    if (from < 0)
        return {};
    const int body = all.indexOf(QLatin1Char('\n'), from) + 1;
    const int end = all.indexOf(QStringLiteral("\n## ["), body);
    return all.mid(body, end < 0 ? -1 : end - body).trimmed();
}
} // namespace

QString Updater::changelog(const QString &version) const
{
    QFile f(QStringLiteral(":/docs/CHANGELOG.md"));
    return f.open(QIODevice::ReadOnly) ? changelogSection(QString::fromUtf8(f.readAll()), version) : QString();
}

Updater::Updater(QObject *parent)
    : QObject(parent)
{
    m_proc.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_proc, &QProcess::readyRead, this, [this] {
        m_log += m_logDecoder(m_proc.readAll());
        if (m_log.size() > 20000) // keep the end: that's where errors are
            m_log = m_log.right(20000);
        emit changed();
    });
    connect(&m_proc, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        if (status != QProcess::NormalExit || code != 0)
            // pkexec: 126 = the password prompt was dismissed or refused.
            return setState(QStringLiteral("error"), code == 126 || code == 127
                                                         ? tr("Not updated: the password was not given.")
                                                         : tr("The package manager stopped with an error (code %1).").arg(code));
        checkInstalled();
    });
    connect(&m_proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            setState(QStringLiteral("error"), tr("Could not start pkexec."));
    });
}

bool Updater::remind() const
{
    return QSettings().value(QStringLiteral("updates/remind"), true).toBool();
}

void Updater::setRemind(bool on)
{
    QSettings().setValue(QStringLiteral("updates/remind"), on);
    emit changed();
}

bool Updater::shouldOffer() const
{
    return m_state == QLatin1String("available") && remind()
           && QSettings().value(QStringLiteral("updates/skipped")).toString() != m_latest;
}

void Updater::skip(const QString &version)
{
    QSettings().setValue(QStringLiteral("updates/skipped"), version);
    emit changed();
}

QString Updater::system() const
{
#ifdef Q_OS_LINUX
    const QString name = osRelease().value(QStringLiteral("PRETTY_NAME"));
    if (!name.isEmpty())
        return name;
#endif
    return QSysInfo::prettyProductName();
}

QString Updater::updateCommand() const
{
    return packageManager().shown;
}

bool Updater::canUpgrade() const
{
    // Only a packaged Kryu (under /usr), and only with pkexec to ask for the password.
    return supported() && !packageManager().run.isEmpty()
           && QCoreApplication::applicationFilePath().startsWith(QLatin1String("/usr/"))
           && !QStandardPaths::findExecutable(QStringLiteral("pkexec")).isEmpty();
}

void Updater::upgrade()
{
    if (!canUpgrade() || m_proc.state() != QProcess::NotRunning)
        return;
    m_log.clear();
    m_logDecoder.resetState();
    setState(QStringLiteral("upgrading"));
    m_proc.start(QStringLiteral("pkexec"), packageManager().run);
}

// After the package manager: is the new version really installed? Copr and
// OBS publish a while after GitHub, so "nothing to do" is common at first.
void Updater::checkInstalled()
{
    QProcess q;
    const QStringList query = packageManager().query;
    q.start(query.first(), query.mid(1));
    q.waitForFinished(10000);
    const QString installed = QString::fromUtf8(q.readAllStandardOutput()).trimmed();
    if (QVersionNumber::fromString(installed) >= QVersionNumber::fromString(m_latest))
        return setState(QStringLiteral("upgraded"));
    setState(QStringLiteral("error"),
             tr("Your package repository doesn't have Kryu %1 yet (installed: %2). Try again later.")
                 .arg(m_latest, installed.isEmpty() ? QStringLiteral("?") : installed));
}

void Updater::restart()
{
#ifndef Q_OS_WIN
    // Waits for this Kryu to quit (one Kryu at a time), then starts the new one.
    const QString script = QStringLiteral("while kill -0 %1 2>/dev/null; do sleep 0.2; done; exec \"$0\"")
                               .arg(QCoreApplication::applicationPid());
    if (QProcess::startDetached(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), script, QCoreApplication::applicationFilePath()}))
        QCoreApplication::quit();
#endif
}

void Updater::fetchNotes(const QString &tag)
{
    QNetworkRequest req{QUrl(QString::fromLatin1(kReleaseApi) + tag)};
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Kryu/" KRYU_VERSION));
    req.setRawHeader("Accept", "application/vnd.github+json");
    QNetworkReply *reply = m_network.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, tag] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError)
            m_notes = QJsonDocument::fromJson(reply->readAll()).object().value(QStringLiteral("body")).toString();
        if (!m_notes.isEmpty())
            return emit changed();
        // GitHub's API allows 60 calls an hour per address: the tag's
        // CHANGELOG.md has no such limit; failing that, a link.
        QNetworkRequest raw{QUrl(QString::fromLatin1(kRawChangelog).arg(tag))};
        raw.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Kryu/" KRYU_VERSION));
        QNetworkReply *r = m_network.get(raw);
        connect(r, &QNetworkReply::finished, this, [this, r] {
            r->deleteLater();
            if (r->error() == QNetworkReply::NoError)
                m_notes = changelogSection(QString::fromUtf8(r->readAll()), m_latest);
            if (m_notes.isEmpty())
                m_notes = QStringLiteral("[%1](%2)").arg(tr("Read what's new on GitHub"), m_releaseUrl);
            emit changed();
        });
    });
}

bool Updater::supported() const
{
#ifdef KRYU_SELF_UPDATE
    // Flatpak updates a Flatpak, as the package manager does a package.
    static const bool flatpak = QFile::exists(QStringLiteral("/.flatpak-info"));
    return !flatpak;
#else
    return false;
#endif
}

bool Updater::canInstall() const
{
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    return supported();
#else
    return false;
#endif
}

void Updater::setState(const QString &state, const QString &error)
{
    m_state = state;
    m_error = error;
    emit changed();
}

void Updater::check()
{
    if (!supported() || m_reply)
        return;
    setState(QStringLiteral("checking"));
    // No API call (60 requests/hour per IP): github.com/…/releases/latest
    // redirects to …/releases/tag/vX.Y.Z.
    QNetworkRequest req{QUrl(QString::fromLatin1(kLatestPage))};
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Kryu/" KRYU_VERSION));
    m_reply = m_network.head(req);
    connect(m_reply, &QNetworkReply::finished, this, [this, reply = m_reply.data()] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError)
            return setState(QStringLiteral("error"), reply->errorString());
        m_releaseUrl = reply->url().toString();
        const QString tag = m_releaseUrl.section(QLatin1Char('/'), -1);
        m_latest = tag.startsWith(QLatin1Char('v')) ? tag.mid(1) : tag;
        const bool newer = QVersionNumber::fromString(m_latest) > QVersionNumber::fromString(QStringLiteral(KRYU_VERSION));
        if (newer && m_notes.isEmpty())
            fetchNotes(tag);
        if (!newer || !canInstall())
            return setState(newer ? QStringLiteral("available") : QStringLiteral("latest"));
        // Windows/macOS: a release whose installer isn't attached (yet) counts as none.
        m_assetName = assetName();
        m_assetUrl = QStringLiteral("https://github.com/Anifyuli/kryu-android-sdk-manager/releases/download/%1/%2")
                         .arg(tag, m_assetName);
        QNetworkRequest asset{QUrl(m_assetUrl)};
        asset.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Kryu/" KRYU_VERSION));
        m_reply = m_network.head(asset);
        connect(m_reply, &QNetworkReply::finished, this, [this, reply = m_reply.data()] {
            reply->deleteLater();
            setState(reply->error() == QNetworkReply::NoError ? QStringLiteral("available")
                                                              : QStringLiteral("latest"));
        });
    });
}

void Updater::install()
{
    if (!canInstall() || m_assetUrl.isEmpty() || m_reply
        || (m_state != QLatin1String("available") && m_state != QLatin1String("error")))
        return;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    const QString file = dir + QLatin1Char('/') + m_assetName;
    auto *out = new QFile(file, this);
    if (!out->open(QIODevice::WriteOnly)) {
        delete out;
        return setState(QStringLiteral("error"), tr("Cannot write %1").arg(file));
    }
    m_progress = 0;
    setState(QStringLiteral("downloading"));
    QNetworkRequest req{QUrl(m_assetUrl)};
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Kryu/" KRYU_VERSION));
    m_reply = m_network.get(req);
    connect(m_reply, &QNetworkReply::readyRead, this, [this, out] { out->write(m_reply->readAll()); });
    connect(m_reply, &QNetworkReply::downloadProgress, this, [this](qint64 got, qint64 total) {
        if (total > 0 && int(got * 100 / total) != m_progress) {
            m_progress = int(got * 100 / total);
            emit changed();
        }
    });
    connect(m_reply, &QNetworkReply::finished, this, [this, out, file, reply = m_reply.data()] {
        reply->deleteLater();
        out->write(reply->readAll());
        out->close();
        out->deleteLater();
        m_progress = -1;
        if (reply->error() != QNetworkReply::NoError) {
            QFile::remove(file);
            return setState(QStringLiteral("error"), reply->errorString());
        }
        launchInstaller(file);
    });
}

// A detached helper waits for Kryu to exit, installs, then starts the new
// version; Kryu quits right after starting it.
void Updater::launchInstaller(const QString &file)
{
    const QString pid = QString::number(QCoreApplication::applicationPid());
    bool started = false;
#if defined(Q_OS_WIN)
    const QString exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    const QString native = QDir::toNativeSeparators(file);
    // The .msi upgrades in place (UAC prompt); the .zip unpacks over this folder.
    const QString install = file.endsWith(QLatin1String(".msi"))
        ? QStringLiteral("Start-Process msiexec.exe -Wait -ArgumentList '/i',%1,'/passive'")
              .arg(psQuote(QLatin1Char('"') + native + QLatin1Char('"')))
        : QStringLiteral("Expand-Archive -LiteralPath %1 -DestinationPath %2 -Force")
              .arg(psQuote(native), psQuote(QDir::toNativeSeparators(QCoreApplication::applicationDirPath())));
    const QString script = QStringLiteral("Wait-Process -Id %1 -ErrorAction SilentlyContinue; %2; Start-Process %3")
                               .arg(pid, install, psQuote(exe));
    started = QProcess::startDetached(QStringLiteral("powershell.exe"),
                                      {QStringLiteral("-NoProfile"), QStringLiteral("-ExecutionPolicy"),
                                       QStringLiteral("Bypass"), QStringLiteral("-WindowStyle"),
                                       QStringLiteral("Hidden"), QStringLiteral("-Command"), script});
#elif defined(Q_OS_MACOS)
    const QString bundle = QDir(QCoreApplication::applicationDirPath() + QStringLiteral("/../..")).canonicalPath();
    if (!bundle.endsWith(QLatin1String(".app"))) {
        // Not running from a bundle: let the user drag it from the dmg.
        started = QProcess::startDetached(QStringLiteral("open"), {file});
    } else {
        // The old bundle goes to the Trash, not rm: nothing is deleted for good.
        const QString script = QStringLiteral(
            "while kill -0 %1 2>/dev/null; do sleep 0.5; done; "
            "m=$(mktemp -d) && hdiutil attach -nobrowse -noautoopen -mountpoint \"$m\" %2 >/dev/null && "
            "for a in \"$m\"/*.app; do ditto \"$a\" %3.new; done && "
            "mv %3 ~/.Trash/\"Kryu $(date +%Y%m%d-%H%M%S).app\" && mv %3.new %3; "
            "hdiutil detach \"$m\" >/dev/null; open %3")
            .arg(pid, shQuote(file), shQuote(bundle));
        started = QProcess::startDetached(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), script});
    }
#endif
    if (!started)
        return setState(QStringLiteral("error"), tr("Could not start the installer."));
    setState(QStringLiteral("installing"));
    QCoreApplication::quit();
}
