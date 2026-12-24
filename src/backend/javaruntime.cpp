#include "javaruntime.h"

#include "appsettings.h"
#include "logmodel.h"

#include <QDir>
#include <QFile>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSysInfo>

namespace {
const QString kLogSource = QStringLiteral("sdk"); // Logs page source
const char kLatest[] = "https://github.com/JetBrains/JetBrainsRuntime/releases/latest";
const char kAssets[] = "https://cache-redirector.jetbrains.com/intellij-jbr/";

// <data>/Kryu/jbr/current: one place for the app and `kryu` (their
// app names differ, so AppDataLocation would give each its own copy).
QString root()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Kryu/jbr");
}

QNetworkRequest request(const QUrl &url)
{
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Kryu/" KRYU_VERSION));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    return req;
}
} // namespace

JavaRuntime::JavaRuntime(AppSettings *settings, LogModel *log, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_log(log)
{
    m_proc.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_proc, &QProcess::finished, this, [this](int code) {
        QFile::remove(m_tmpDir + QStringLiteral("/jbr.tar.gz"));
        // The archive holds one folder, jbr-<version>-<os>-<arch>-b<build>.
        const QStringList dirs = QDir(m_tmpDir).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        if (code != 0 || dirs.size() != 1)
            return fail(tr("Could not unpack Kryu's Java (tar exit %1): %2").arg(code).arg(QString::fromLocal8Bit(m_proc.readAll()).trimmed()));
        // Swap in place: the new release becomes "current", the old one goes.
        QDir(root() + QStringLiteral("/current")).removeRecursively();
        QDir().mkpath(root());
        if (!QDir().rename(m_tmpDir + QLatin1Char('/') + dirs.first(), root() + QStringLiteral("/current")))
            return fail(tr("Could not move Kryu's Java into %1.").arg(root()));
        QDir(m_tmpDir).removeRecursively();
        m_progress = -1;
        m_log->info(kLogSource, tr("Kryu's Java (JBR %1) is installed.").arg(version()));
        m_settings->applyJava();
        emit changed();
    });
}

QString JavaRuntime::home()
{
    const QString dir = root() + QStringLiteral("/current");
    // macOS keeps the JDK inside a bundle.
    for (const QString &h : {dir + QStringLiteral("/Contents/Home"), dir}) {
#ifdef Q_OS_WIN
        if (QFileInfo::exists(h + QStringLiteral("/bin/java.exe")))
#else
        if (QFileInfo::exists(h + QStringLiteral("/bin/java")))
#endif
            return h;
    }
    return {};
}

QString JavaRuntime::version() const
{
    QFile release(home() + QStringLiteral("/release"));
    if (!release.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    static const QRegularExpression re(QStringLiteral("JAVA_VERSION=\"([^\"]+)\""));
    return re.match(QString::fromUtf8(release.readAll())).captured(1);
}

QString JavaRuntime::problem(const QString &out, const QString &tool)
{
    if (out.contains(QLatin1String("JAVA_HOME is not set")) || out.contains(QLatin1String("no 'java' command"))
        || out.contains(QLatin1String("JAVA_HOME is set to an invalid directory")))
        return tr("%1 needs Java 17 or newer, and none was found. In Settings, set Java for SDK tools to "
                  "Kryu (JBR) to let Kryu download one, or install a JDK.").arg(tool);
    if (out.contains(QLatin1String("UnsupportedClassVersionError")) || out.contains(QLatin1String("class file version")))
        return tr("%1 needs Java 17 or newer; the Java in use is older. In Settings, set Java for SDK "
                  "tools to Kryu (JBR), or choose a newer JDK.").arg(tool);
    return {};
}

void JavaRuntime::fail(const QString &why)
{
    if (m_file) {
        m_file->close();
        delete m_file;
        m_file = nullptr;
    }
    if (!m_tmpDir.isEmpty())
        QDir(m_tmpDir).removeRecursively();
    m_progress = -1;
    m_log->error(kLogSource, why);
    emit changed();
}

void JavaRuntime::install()
{
    if (busy())
        return;
    m_progress = 0;
    m_log->info(kLogSource, tr("Looking up the latest JetBrains Runtime …"));
    // github.com/…/releases/latest redirects to …/tag/jbr-release-<version>b<build>.
    m_reply = m_network.head(request(QUrl(QString::fromLatin1(kLatest))));
    emit changed(); // busy from here on
    connect(m_reply, &QNetworkReply::finished, this, [this, reply = m_reply.data()] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError)
            return fail(tr("Could not reach GitHub for the JetBrains Runtime: %1").arg(reply->errorString()));
        download(reply->url().toString().section(QLatin1Char('/'), -1));
    });
}

void JavaRuntime::download(const QString &tag)
{
    static const QRegularExpression tagRe(QStringLiteral("^jbr-release-([0-9.]+)(b[0-9.]+)$"));
    const auto m = tagRe.match(tag);
    if (!m.hasMatch())
        return fail(tr("Unexpected JetBrains Runtime release: %1").arg(tag));
#if defined(Q_OS_WIN)
    const QString os = QStringLiteral("windows");
#elif defined(Q_OS_MACOS)
    const QString os = QStringLiteral("osx");
#else
    const QString os = QStringLiteral("linux");
#endif
    const QString arch = QSysInfo::currentCpuArchitecture() == QLatin1String("arm64") ? QStringLiteral("aarch64")
                                                                                        : QStringLiteral("x64");
    // Plain JBR (no JCEF): what the SDK tools need, and a full JDK too.
    const QString name = QStringLiteral("jbr-%1-%2-%3-%4.tar.gz").arg(m.captured(1), os, arch, m.captured(2));

    m_tmpDir = root() + QStringLiteral("/.download");
    QDir(m_tmpDir).removeRecursively();
    QDir().mkpath(m_tmpDir);
    m_file = new QFile(m_tmpDir + QStringLiteral("/jbr.tar.gz"));
    if (!m_file->open(QIODevice::WriteOnly))
        return fail(tr("Cannot write %1").arg(m_file->fileName()));
    m_log->info(kLogSource, tr("Downloading %1 …").arg(name));
    m_reply = m_network.get(request(QUrl(QString::fromLatin1(kAssets) + name)));
    connect(m_reply, &QNetworkReply::readyRead, this, [this] { m_file->write(m_reply->readAll()); });
    connect(m_reply, &QNetworkReply::downloadProgress, this, [this](qint64 got, qint64 total) {
        const int p = total > 0 ? int(got * 100 / total) : -1;
        if (p != m_progress) {
            m_progress = p;
            emit changed();
        }
    });
    connect(m_reply, &QNetworkReply::finished, this, [this, reply = m_reply.data()] {
        reply->deleteLater();
        m_file->write(reply->readAll());
        m_file->close();
        delete m_file;
        m_file = nullptr;
        if (reply->error() != QNetworkReply::NoError)
            return fail(tr("Downloading the JetBrains Runtime failed: %1").arg(reply->errorString()));
        extract();
    });
}

void JavaRuntime::extract()
{
    m_progress = -1;
    emit changed();
    // tar ships with Linux, macOS and Windows 10 and later.
    m_proc.setWorkingDirectory(m_tmpDir);
    m_proc.start(QStringLiteral("tar"), {QStringLiteral("-xzf"), QStringLiteral("jbr.tar.gz")});
}
