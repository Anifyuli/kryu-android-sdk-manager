#include "updater.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QNetworkReply>
#include <QProcess>
#include <QStandardPaths>
#include <QSysInfo>
#include <QVersionNumber>

namespace {
const char kLatestPage[] = "https://github.com/Anifyuli/kryu-android-sdk-manager/releases/latest";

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
} // namespace

Updater::Updater(QObject *parent)
    : QObject(parent)
{
}

bool Updater::supported() const
{
#ifdef KRYU_SELF_UPDATE
    return true;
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
    if (!canInstall() || m_state != QLatin1String("available") || m_reply)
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
