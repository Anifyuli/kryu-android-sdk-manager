#include "avdmanager.h"

#include "appsettings.h"
#include "commandrunner.h"
#include "logmodel.h"
#include "sdkmanager.h"

#include <algorithm>

#include <QDir>
#include <QDirIterator>
#include <functional>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTextStream>
#include <QXmlStreamReader>

AvdManager::AvdManager(AppSettings *settings, SdkManager *sdk, CommandRunner *runner,
                       LogModel *log, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_sdk(sdk)
    , m_runner(runner)
    , m_log(log)
{
    connect(m_runner, &CommandRunner::commandFinished, this, &AvdManager::onRunnerFinished);
    connect(m_sdk, &SdkManager::packagesChanged, this, &AvdManager::rebuildSystemImages);
    connect(m_settings, &AppSettings::sdkPathChanged, this, &AvdManager::refresh);
    connect(m_settings, &AppSettings::toolsSourceChanged, this, &AvdManager::refresh);
    connect(m_runner, &CommandRunner::busyChanged, this, [this] {
        emit busyChanged();
        // Queued: busyChanged(false) fires before commandFinished, so starting
        // the next command here would steal the previous command's result.
        if (!m_runner->busy())
            QMetaObject::invokeMethod(this, &AvdManager::runDeferred, Qt::QueuedConnection);
    });
}

bool AvdManager::busy() const { return m_runner->busy(); }
QVariantList AvdManager::avds() const { return m_avds; }
QVariantList AvdManager::systemImages() const { return m_systemImages; }
QVariantList AvdManager::devices() const { return m_devices; }
// Device specs (screen, density, Play Store, API range, skin) are not in
// `avdmanager list device`; read them from sdklib's bundled XML like Studio.
void AvdManager::loadDeviceCatalog()
{
    QString jar;
    QDirIterator it(m_settings->sdkPath() + QStringLiteral("/cmdline-tools"),
                    {QStringLiteral("sdklib.core.jar"), QStringLiteral("tools.sdklib.jar")},
                    QDir::Files, QDirIterator::Subdirectories);
    if (it.hasNext())
        jar = it.next();
    if (jar.isEmpty() || jar == m_deviceCatalogJar)
        return;
    m_deviceCatalogJar = jar;
    m_deviceCatalog.clear();

    const QStringList files = {QStringLiteral("nexus"), QStringLiteral("devices"), QStringLiteral("tv"),
                               QStringLiteral("wear"), QStringLiteral("automotive"),
                               QStringLiteral("desktop"), QStringLiteral("xr")};
    for (const QString &f : files) {
        const QString entry = QStringLiteral("com/android/sdklib/devices/%1.xml").arg(f);
        QProcess p;
#ifdef Q_OS_WIN
        p.start(QStringLiteral("tar"), {QStringLiteral("-xOf"), jar, entry});
#else
        p.start(QStringLiteral("unzip"), {QStringLiteral("-p"), jar, entry});
#endif
        if (!p.waitForFinished(10000) || p.exitCode() != 0)
            continue;
        QXmlStreamReader xml(p.readAllStandardOutput());
        QVariantMap dev;
        bool inScreen = false;
        while (!xml.atEnd()) {
            xml.readNext();
            const QString tag = xml.name().toString();
            if (xml.isStartElement()) {
                if (tag == QLatin1String("device")) {
                    dev = {{"obsolete", xml.attributes().value(QLatin1String("deprecated")) == QLatin1String("true")}};
                } else if (tag == QLatin1String("screen")) {
                    inScreen = true;
                } else if (tag == QLatin1String("hinge")) {
                    dev.insert(QStringLiteral("foldable"), true);
                    xml.skipCurrentElement();
                } else if (tag == QLatin1String("name") && !dev.contains(QStringLiteral("name"))) {
                    dev.insert(QStringLiteral("name"), xml.readElementText().trimmed());
                } else if (tag == QLatin1String("id")) {
                    dev.insert(QStringLiteral("id"), xml.readElementText().trimmed());
                } else if (tag == QLatin1String("manufacturer")) {
                    dev.insert(QStringLiteral("oem"), xml.readElementText().trimmed());
                } else if (tag == QLatin1String("playstore-enabled")) {
                    dev.insert(QStringLiteral("play"), xml.readElementText().trimmed() == QLatin1String("true"));
                } else if (tag == QLatin1String("tag-id")) {
                    dev.insert(QStringLiteral("tagId"), xml.readElementText().trimmed());
                } else if (tag == QLatin1String("skin")) {
                    dev.insert(QStringLiteral("skin"), QFileInfo(xml.readElementText().trimmed()).fileName());
                } else if (tag == QLatin1String("ram")) {
                    qint64 v = xml.readElementText().trimmed().toLongLong();
                    dev.insert(QStringLiteral("ram"), v); // MiB in all bundled profiles
                } else if (tag == QLatin1String("api-level")) {
                    // "min-max"; open-ended "35-" means 35+ (as Studio shows).
                    const QString api = xml.readElementText().trimmed();
                    dev.insert(QStringLiteral("minApi"), api.section(QLatin1Char('-'), 0, 0).remove(QLatin1Char('+')).toDouble());
                } else if (inScreen && tag == QLatin1String("x-dimension") && !dev.contains(QStringLiteral("width"))) {
                    dev.insert(QStringLiteral("width"), xml.readElementText().trimmed().toInt());
                } else if (inScreen && tag == QLatin1String("y-dimension") && !dev.contains(QStringLiteral("height"))) {
                    dev.insert(QStringLiteral("height"), xml.readElementText().trimmed().toInt());
                } else if (inScreen && tag == QLatin1String("diagonal-length")) {
                    dev.insert(QStringLiteral("diagonal"), xml.readElementText().trimmed().toDouble());
                } else if (inScreen && tag == QLatin1String("pixel-density")) {
                    QString d = xml.readElementText().trimmed();
                    static const QHash<QString, int> named = {{"ldpi", 120}, {"mdpi", 160}, {"tvdpi", 213},
                                                              {"hdpi", 240}, {"xhdpi", 320}, {"xxhdpi", 480},
                                                              {"xxxhdpi", 640}};
                    dev.insert(QStringLiteral("density"),
                               named.contains(d) ? named.value(d) : QString(d).remove(QLatin1String("dpi")).toInt());
                }
            } else if (xml.isEndElement()) {
                if (tag == QLatin1String("screen")) {
                    inScreen = false;
                } else if (tag == QLatin1String("device")) {
                    const QString tagId = dev.value(QStringLiteral("tagId")).toString();
                    QString cat = QStringLiteral("phone");
                    if (tagId.contains(QLatin1String("tv")))
                        cat = QStringLiteral("tv");
                    else if (tagId.contains(QLatin1String("wear")))
                        cat = QStringLiteral("wear");
                    else if (tagId.contains(QLatin1String("automotive")))
                        cat = QStringLiteral("car");
                    else if (tagId.contains(QLatin1String("desktop")))
                        cat = QStringLiteral("desktop");
                    else if (tagId.contains(QLatin1String("xr")) || tagId.contains(QLatin1String("glasses")))
                        cat = QStringLiteral("xr");
                    else if (!dev.value(QStringLiteral("foldable")).toBool()
                             && dev.value(QStringLiteral("diagonal")).toDouble() >= 7.0)
                        cat = QStringLiteral("tablet");
                    dev.insert(QStringLiteral("category"), cat);
                    const QString id = dev.value(QStringLiteral("id"), dev.value(QStringLiteral("name"))).toString();
                    dev.remove(QStringLiteral("id"));
                    if (!id.isEmpty())
                        m_deviceCatalog.insert(id, dev);
                }
            }
        }
    }
}

QVariantList AvdManager::imageCatalog() const { return m_imageCatalog; }

void AvdManager::createVirtualDevice(const QVariantMap &spec)
{
    const QString display = spec.value(QStringLiteral("name")).toString().trimmed();
    const QString image = spec.value(QStringLiteral("image")).toString();
    if (display.isEmpty() || image.isEmpty()) {
        m_log->warning(tr("A name and a system image are required."));
        return;
    }
    // AVD id like Studio: display name with unsupported characters -> '_',
    // made unique so an existing AVD is never overwritten.
    QString base = display;
    base.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]")), QStringLiteral("_"));
    QString id = base;
    for (int n = 2; QFileInfo::exists(avdPathFor(id)); ++n)
        id = QStringLiteral("%1_%2").arg(base).arg(n);

    QVariantMap config = spec.value(QStringLiteral("config")).toMap();
    config.insert(QStringLiteral("displayName"), display);
    // Expanded storage: "" none, "<n>M" new card, or an existing image file.
    const QString sdcard = spec.value(QStringLiteral("sdcard")).toString().trimmed();
    if (!sdcard.isEmpty() && !QRegularExpression(QStringLiteral("^[0-9]+[KMG]$")).match(sdcard).hasMatch()
        && !QFileInfo(sdcard).isFile()) {
        m_log->error(tr("SD card image not found: %1").arg(sdcard));
        return;
    }
    config.insert(QStringLiteral("sdCard"), sdcard.isEmpty() ? QStringLiteral("no") : QStringLiteral("yes"));

    bool installed = false;
    for (const QVariant &v : std::as_const(m_systemImages))
        installed |= v.toMap().value(QStringLiteral("path")).toString() == image;
    if (!installed) {
        m_pendingCreate = {{"name", id}, {"image", image}, {"sdcard", sdcard},
                           {"device", spec.value(QStringLiteral("device"))}, {"config", config}};
        emit pendingCreateChanged();
        m_log->info(tr("Downloading %1 before creating '%2' …").arg(image, display));
        // ponytail: if the download fails the request stays pending until the
        // next successful install of that image or an app restart.
        m_sdk->install(image);
        return;
    }
    m_createConfig = config;
    m_createSdcard = sdcard;
    createAvd(id, image, spec.value(QStringLiteral("device")).toString());
}

QVariantList AvdManager::skins() const { return m_skins; }

QString AvdManager::userSkinsDir() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/skins");
}

// Frames that ship with Kryu (qrc:/skins), copied out as real files so the
// emulator can use them too. Rewritten when the bundled copy changes.
static QString kryuSkinsDir()
{
    const QString root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                         + QStringLiteral("/kryu-skins");
    QDirIterator it(QStringLiteral(":/skins"), QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString src = it.next();
        const QString dst = root + src.mid(QStringLiteral(":/skins").size());
        if (QFileInfo(dst).size() == QFileInfo(src).size())
            continue;
        QDir().mkpath(QFileInfo(dst).absolutePath());
        QFile::remove(dst);
        QFile::copy(src, dst);
        QFile::setPermissions(dst, QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther);
    }
    return root;
}

namespace {
// phone | tablet | fold | tv | wear | car, from system image tag, device
// profile name and smallest screen width in dp (>= 600dp = tablet).
QString deviceType(const QVariantMap &avd)
{
    const QString tag = avd.value(QStringLiteral("tag")).toString();
    const QString dev = avd.value(QStringLiteral("device")).toString().toLower();
    if (tag.contains(QLatin1String("tv")) || dev.startsWith(QLatin1String("tv")))
        return QStringLiteral("tv");
    if (tag.contains(QLatin1String("wear")) || dev.contains(QLatin1String("wear")))
        return QStringLiteral("wear");
    if (tag.contains(QLatin1String("automotive")) || dev.contains(QLatin1String("automotive")))
        return QStringLiteral("car");
    if (dev.contains(QLatin1String("fold")))
        return QStringLiteral("fold");
    if (dev.contains(QLatin1String("tablet")))
        return QStringLiteral("tablet");
    const int w = avd.value(QStringLiteral("lcdWidth")).toInt();
    const int h = avd.value(QStringLiteral("lcdHeight")).toInt();
    const int density = avd.value(QStringLiteral("density")).toInt();
    if (w > 0 && h > 0 && density > 0 && qMin(w, h) * 160 / density >= 600)
        return QStringLiteral("tablet");
    return QStringLiteral("phone");
}

// A usable emulator skin is a directory with a `layout` file.
bool isSkinDir(const QString &dir)
{
    return QFileInfo::exists(dir + QStringLiteral("/layout"));
}

// "pixel_9_pro_xl" -> "Pixel 9 Pro XL"
QString prettySkinName(const QString &name)
{
    static const QStringList upper = {QStringLiteral("xl"), QStringLiteral("tv"), QStringLiteral("4k"),
                                      QStringLiteral("5g"), QStringLiteral("fe")};
    QStringList words = QString(name).replace(QLatin1Char('-'), QLatin1Char('_')).split(QLatin1Char('_'), Qt::SkipEmptyParts);
    for (QString &w : words) {
        if (upper.contains(w.toLower()) || w.contains(QRegularExpression(QStringLiteral("^[A-Z0-9]+$"))))
            w = w.toUpper();
        else
            w[0] = w.at(0).toUpper();
    }
    return words.join(QLatin1Char(' ')).replace(QStringLiteral("Wearos"), QStringLiteral("Wear OS"));
}

// Android Studio ships the device frames it shows in the AVD wizard here.
QStringList studioSkinDirs()
{
    const QString home = QDir::homePath();
    const QString rel = QStringLiteral("/plugins/android/resources/device-art-resources");
    QStringList studios = {
#if defined(Q_OS_MACOS)
        QStringLiteral("/Applications/Android Studio.app/Contents"),
#elif defined(Q_OS_WIN)
        QStringLiteral("C:/Program Files/Android/Android Studio"),
#else
        QStringLiteral("/opt/android-studio"), QStringLiteral("/usr/local/android-studio"),
        home + QStringLiteral("/android-studio"),
        QStringLiteral("/var/lib/flatpak/app/com.google.AndroidStudio/current/active/files/extra/android-studio"),
#endif
    };
    const QDir toolbox(home + QStringLiteral("/.local/share/JetBrains/Toolbox/apps"));
    for (const QString &app : toolbox.entryList({QStringLiteral("android-studio*")}, QDir::Dirs))
        studios << toolbox.absoluteFilePath(app);
    QStringList out;
    for (const QString &s : std::as_const(studios))
        out << s + rel;
    return out;
}
} // namespace

void AvdManager::scanSkins()
{
    const QString sdk = m_settings->sdkPath();
    // Order = priority when the same skin name exists in several places.
    QList<QPair<QString, QString>> roots = {
        {userSkinsDir(), tr("Imported")},
        {kryuSkinsDir(), tr("Kryu")},
        {sdk + QStringLiteral("/skins"), tr("SDK")},
    };
    for (const QString &dir : studioSkinDirs())
        roots.append({dir, tr("Android Studio")});
    const QDir platforms(sdk + QStringLiteral("/platforms"));
    QStringList platformDirs = platforms.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    std::sort(platformDirs.begin(), platformDirs.end(), std::greater<QString>());
    for (const QString &p : platformDirs)
        roots.append({platforms.absoluteFilePath(p) + QStringLiteral("/skins"), tr("Generic")});

    QStringList seen;
    m_skins.clear();
    for (const auto &root : roots) {
        const QDir dir(root.first);
        for (const QString &name : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QString path = dir.absoluteFilePath(name);
            if (seen.contains(name) || !isSkinDir(path))
                continue;
            seen << name;
            m_skins.append(QVariantMap{{"name", name}, {"label", prettySkinName(name)},
                                       {"path", path}, {"source", root.second}});
        }
    }
    std::sort(m_skins.begin(), m_skins.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("label")).toString().localeAwareCompare(
                   b.toMap().value(QStringLiteral("label")).toString()) < 0;
    });
    emit skinsChanged();
}

bool AvdManager::importSkin(const QUrl &source)
{
    const QString path = source.isLocalFile() ? source.toLocalFile() : source.toString();
    const QFileInfo info(path);
    if (!info.exists()) {
        m_log->error(tr("Skin source not found: %1").arg(path));
        return false;
    }
    QDir().mkpath(userSkinsDir());
    QString folder = path;
    QString tempDir;

    if (info.isFile()) { // .zip from a vendor (e.g. Samsung Galaxy skins)
        tempDir = userSkinsDir() + QStringLiteral("/.import-tmp");
        QDir(tempDir).removeRecursively();
        QDir().mkpath(tempDir);
#ifdef Q_OS_WIN
        const int rc = QProcess::execute(QStringLiteral("powershell"),
            {QStringLiteral("-NoProfile"), QStringLiteral("-Command"),
             QStringLiteral("Expand-Archive -LiteralPath $args[0] -DestinationPath $args[1] -Force"),
             path, tempDir});
#else
        const int rc = QProcess::execute(QStringLiteral("unzip"), {QStringLiteral("-q"), QStringLiteral("-o"), path,
                                                                   QStringLiteral("-d"), tempDir});
#endif
        if (rc != 0) {
            m_log->error(tr("Could not extract %1 (is it a zip?).").arg(path));
            QDir(tempDir).removeRecursively();
            return false;
        }
        folder = tempDir;
    }

    // Find skin folders (dirs containing `layout`) up to three levels deep.
    QStringList found;
    std::function<void(const QString &, int)> walk = [&](const QString &dir, int depth) {
        if (isSkinDir(dir)) {
            found << dir;
            return;
        }
        if (depth == 0)
            return;
        for (const QString &sub : QDir(dir).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
            walk(dir + QLatin1Char('/') + sub, depth - 1);
    };
    walk(folder, 3);

    int copied = 0;
    for (const QString &skinDir : std::as_const(found)) {
        QString name = QFileInfo(skinDir).fileName();
        if (skinDir == tempDir) // zip had the files at its root
            name = info.completeBaseName();
        name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_.-]+")), QStringLiteral("_"));
        const QString target = userSkinsDir() + QLatin1Char('/') + name;
        QDir(target).removeRecursively();
        QDir().mkpath(target);
        QDirIterator it(skinDir, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        bool ok = true;
        while (it.hasNext()) {
            const QString src = it.next();
            const QString dst = target + src.mid(skinDir.size());
            ok = it.fileInfo().isDir() ? QDir().mkpath(dst) : QFile::copy(src, dst);
            if (!ok)
                break;
        }
        if (ok) {
            ++copied;
            m_log->info(tr("Imported device frame '%1'.").arg(name));
        }
    }
    if (!tempDir.isEmpty())
        QDir(tempDir).removeRecursively();
    if (copied == 0) {
        m_log->error(tr("No emulator skin (a folder with a 'layout' file) found in %1.").arg(path));
        return false;
    }
    scanSkins();
    return true;
}

QString AvdManager::avdHome() const
{
    // Same lookup order as avdmanager / Android Studio.
    const QString avdHome = qEnvironmentVariable("ANDROID_AVD_HOME");
    if (!avdHome.isEmpty())
        return avdHome;
    const QString userHome = qEnvironmentVariable("ANDROID_USER_HOME");
    return (userHome.isEmpty() ? QDir::homePath() + QStringLiteral("/.android") : userHome)
           + QStringLiteral("/avd");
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
#ifdef Q_OS_WIN
    const QString exe = QStringLiteral("avdmanager.bat");
#else
    const QString exe = QStringLiteral("avdmanager");
#endif
    const QString sdk = m_settings->sdkPath();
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
    const QDir cmdlineDir(sdk + QStringLiteral("/cmdline-tools"));
    if (cmdlineDir.exists()) {
        QStringList versions = cmdlineDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        versions.removeAll(QStringLiteral("latest"));
        std::sort(versions.begin(), versions.end(), std::greater<QString>());
        versions.prepend(QStringLiteral("latest"));
        for (const QString &ver : versions) {
            const QString candidate = cmdlineDir.absoluteFilePath(ver) + QStringLiteral("/bin/") + exe;
            if (QFileInfo::exists(candidate))
                return candidate;
        }
    }
    const QString sys = QStandardPaths::findExecutable(exe);
    return sys;
}

QString AvdManager::shellQuote(const QString &value) const
{
    return QLatin1Char('\'') + QString(value).replace(QLatin1Char('\''), QStringLiteral("'\\''"))
           + QLatin1Char('\'');
}

void AvdManager::refresh()
{
    scanAvds();
    scanSkins();
    rebuildSystemImages();

    // Device definitions from `avdmanager list device`. The runner may be
    // busy with an AVD creation; retry once it frees up.
    const QString tool = avdmanagerPath();
    if (tool.isEmpty()) {
        m_devices.clear();
        emit devicesChanged();
        return;
    }
    if (m_runner->busy()) {
        m_devicesRetry = true;
        return;
    }
    startDevicesList();
}

void AvdManager::rebuildSystemImages()
{
    // System images: installed packages under system-images, accepting both
    // the classic `system-images;...` and the new CLI `system-images/...` form.
    m_systemImages.clear();
    const QVariantList installed = m_sdk->installed();
    for (const QVariant &entry : installed) {
        const QVariantMap map = entry.toMap();
        const QString path = map.value(QStringLiteral("path")).toString();
        if (path.section(QLatin1Char(';'), 0, 0).section(QLatin1Char('/'), 0, 0)
            != QLatin1String("system-images"))
            continue;
        m_systemImages.append(QVariantMap{
            {"path", path},
            {"description", map.value(QStringLiteral("description"))},
        });
    }

    // Catalog: installed first, then downloadable ones not installed.
    m_imageCatalog.clear();
    QSet<QString> seen;
    const auto addImages = [&](const QVariantList &list, bool isInstalled) {
        for (const QVariant &entry : list) {
            const QVariantMap map = entry.toMap();
            const QString path = map.value(QStringLiteral("path")).toString();
            const QStringList parts = path.split(QRegularExpression(QStringLiteral("[;/]")));
            if (parts.size() < 4 || parts.at(0) != QLatin1String("system-images") || seen.contains(path))
                continue;
            seen.insert(path);
            const QString api = parts.at(1).mid(8); // "android-36.1" -> "36.1"
            const QString tag = parts.at(2);
            QString services = tr("Android Open Source");
            if (tag.contains(QLatin1String("playstore")) || tag == QLatin1String("google-tv"))
                services = tr("Google Play Store");
            else if (tag.startsWith(QLatin1String("google")))
                services = tr("Google APIs");
            // ABIs the image can run through translation (e.g. arm64 on
            // x86_64), from the installed package.xml; unknown before download.
            QStringList translated;
            if (isInstalled) {
                QFile pkg(m_settings->sdkPath() + QLatin1Char('/') + parts.mid(0, 4).join(QLatin1Char('/'))
                          + QStringLiteral("/package.xml"));
                if (pkg.open(QIODevice::ReadOnly)) {
                    QXmlStreamReader xml(&pkg);
                    bool inTranslated = false;
                    while (!xml.atEnd()) {
                        xml.readNext();
                        if (xml.name() == QLatin1String("translatedAbis"))
                            inTranslated = xml.isStartElement();
                        else if (inTranslated && xml.isCharacters() && !xml.isWhitespace())
                            translated << xml.text().toString().split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
                    }
                }
            }
            m_imageCatalog.append(QVariantMap{
                {"path", path}, {"api", api}, {"apiNum", api.toDouble()}, {"tag", tag},
                {"services", services}, {"abi", parts.at(3)}, {"translatedAbis", translated},
                {"description", map.value(QStringLiteral("description"))},
                {"installed", isInstalled},
            });
        }
    };
    addImages(installed, true);
    addImages(m_sdk->available(), false);
    emit systemImagesChanged();

    // Image download for a pending creation finished.
    const QString pendingImage = m_pendingCreate.value(QStringLiteral("image")).toString();
    if (!pendingImage.isEmpty() && seen.contains(pendingImage)) {
        for (const QVariant &v : std::as_const(m_systemImages)) {
            if (v.toMap().value(QStringLiteral("path")).toString() != pendingImage)
                continue;
            const QVariantMap p = m_pendingCreate;
            m_pendingCreate.clear();
            emit pendingCreateChanged();
            m_createConfig = p.value(QStringLiteral("config")).toMap();
            m_createSdcard = p.value(QStringLiteral("sdcard")).toString();
            createAvd(p.value(QStringLiteral("name")).toString(), pendingImage,
                      p.value(QStringLiteral("device")).toString());
            break;
        }
    }
}

void AvdManager::startDevicesList()
{
    const QString tool = avdmanagerPath();
    if (tool.isEmpty())
        return;
    // A rejected run would still consume m_pendingAction and the real
    // output would then arrive untagged and be dropped: queue instead.
    if (m_runner->busy()) {
        m_devicesRetry = true;
        return;
    }
    m_pendingAction = QStringLiteral("devices");
    m_runner->run(tool, {QStringLiteral("list"), QStringLiteral("device")},
                  m_settings->sdkPath());
}

void AvdManager::runDeferred()
{
    if (m_devicesRetry) {
        m_devicesRetry = false;
        startDevicesList();
        return;
    }
    if (!m_deferredValid)
        return;
    const bool shell = m_deferredShell;
    const QString program = m_deferredProgram;
    const QStringList args = m_deferredArgs;
    const QString workDir = m_deferredWorkDir;
    const QString doneAction = m_deferredDoneAction;
    m_deferredValid = false;
    m_pendingAction = doneAction;
    if (shell)
        m_runner->runShell(program, workDir);
    else
        m_runner->run(program, args, workDir);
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
                if (line.startsWith(QLatin1String("avd.ini.displayname=")))
                    entry[QStringLiteral("displayName")] = line.mid(20);
                else if (line.startsWith(QLatin1String("hw.ramSize=")))
                    entry[QStringLiteral("ramSize")] = line.mid(11);
                else if (line.startsWith(QLatin1String("image.sysdir.1=")))
                    entry[QStringLiteral("sysdir")] = line.mid(15);
                else if (line.startsWith(QLatin1String("abi.type=")))
                    entry[QStringLiteral("abi")] = line.mid(9);
                else if (line.startsWith(QLatin1String("tag.id=")))
                    entry[QStringLiteral("tag")] = line.mid(7);
                else if (line.startsWith(QLatin1String("hw.device.name=")))
                    entry[QStringLiteral("device")] = line.mid(15);
                else if (line.startsWith(QLatin1String("hw.lcd.width=")))
                    entry[QStringLiteral("lcdWidth")] = line.mid(13).toInt();
                else if (line.startsWith(QLatin1String("hw.lcd.height=")))
                    entry[QStringLiteral("lcdHeight")] = line.mid(14).toInt();
                else if (line.startsWith(QLatin1String("hw.lcd.density=")))
                    entry[QStringLiteral("density")] = line.mid(15).toInt();
            }
        }
        entry[QStringLiteral("type")] = deviceType(entry);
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
            // New CLI prints `id: 0 or "pixel_6"`; prefer the quoted id since
            // that is what `avdmanager create -d` expects.
            QString rest = line.mid(3).trimmed();
            const int orPos = rest.indexOf(QStringLiteral(" or \""));
            if (orPos >= 0) {
                const int q1 = rest.indexOf(QLatin1Char('"'), orPos + 4);
                const int q2 = rest.indexOf(QLatin1Char('"'), q1 + 1);
                currentId = (q1 >= 0 && q2 > q1) ? rest.mid(q1 + 1, q2 - q1 - 1)
                                                 : rest.section(QLatin1Char(' '), 0, 0);
            } else {
                currentId = rest.section(QLatin1Char(' '), 0, 0);
            }
            currentName.clear();
        } else if (line.startsWith(QLatin1String("Name:"), Qt::CaseInsensitive)
                   && currentId.isEmpty() == false && currentName.isEmpty()) {
            currentName = line.mid(5).trimmed();
        }
    }
    if (!currentId.isEmpty())
        m_devices.append(QVariantMap{{"id", currentId}, {"name", currentName}});
    loadDeviceCatalog();
    for (QVariant &d : m_devices) {
        QVariantMap map = d.toMap();
        const QVariantMap extra = m_deviceCatalog.value(map.value(QStringLiteral("id")).toString());
        for (auto it = extra.cbegin(); it != extra.cend(); ++it)
            if (!map.contains(it.key()))
                map.insert(it.key(), it.value());
        if (!map.contains(QStringLiteral("category")))
            map.insert(QStringLiteral("category"), QStringLiteral("phone"));
        d = map;
    }
    emit devicesChanged();
}

void AvdManager::createAvd(const QString &name, const QString &systemImage,
                           const QString &deviceId, const QString &skinPath)
{
    if (m_createConfig.isEmpty())
        m_createConfig.insert(QStringLiteral("skin"), skinPath);
    if (name.trimmed().isEmpty() || systemImage.isEmpty()) {
        m_log->warning(tr("AVD name and system image are required."));
        m_createConfig.clear();
        m_createSdcard.clear();
        return;
    }
    const QString tool = avdmanagerPath();
    if (tool.isEmpty()) {
        m_log->error(tr("avdmanager not found. Install command-line tools first."));
        m_createConfig.clear();
        m_createSdcard.clear();
        return;
    }
    // avdmanager only accepts the ';' package form; the new CLI lists '/'.
    QStringList args{QStringLiteral("create"), QStringLiteral("avd"),
                     QStringLiteral("-n"), name,
                     QStringLiteral("-k"), QString(systemImage).replace(QLatin1Char('/'), QLatin1Char(';'))};
    if (!deviceId.isEmpty())
        args << QStringLiteral("-d") << deviceId;
    if (!m_createSdcard.isEmpty())
        args << QStringLiteral("-c") << m_createSdcard;
    m_createSdcard.clear();
    // avdmanager asks "Do you wish to create a custom hardware profile? [no]"
    // Pipe the answer through the shell to avoid stdin races.
    QStringList quoted{shellQuote(tool)};
    for (const QString &a : args)
        quoted << shellQuote(a);
    const QString command = QStringLiteral("printf 'no\\n' | %1").arg(quoted.join(QLatin1Char(' ')));
    if (m_runner->busy()) {
        m_deferredValid = true;
        m_deferredShell = true;
        m_deferredProgram = command;
        m_deferredArgs.clear();
        m_deferredWorkDir = m_settings->sdkPath();
        m_deferredDoneAction = QStringLiteral("create:%1").arg(name);
        m_log->info(tr("Another operation is running; AVD '%1' creation queued.").arg(name));
        return;
    }
    m_pendingAction = QStringLiteral("create:%1").arg(name);
    m_runner->runShell(command, m_settings->sdkPath());
    m_log->info(tr("Creating AVD '%1' …").arg(name));
}

QString AvdManager::avdPathFor(const QString &name) const
{
    QString avdPath = avdHome() + QLatin1Char('/') + name + QStringLiteral(".avd");
    const QString iniPath = avdHome() + QLatin1Char('/') + name + QStringLiteral(".ini");
    QFile ini(iniPath);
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
    return avdPath;
}

void AvdManager::deleteAvd(const QString &name)
{
    if (name.isEmpty())
        return;
    QFile::remove(avdHome() + QLatin1Char('/') + name + QStringLiteral(".ini"));
    QDir(avdPathFor(name)).removeRecursively();
    m_log->info(tr("Deleted AVD '%1'.").arg(name));
    scanAvds();
}

namespace {
// Editable config.ini fields: UI name -> ini key + accepted values (regex).
// Values are validated so nothing can inject extra lines into config.ini.
struct AvdField {
    const char *name;
    const char *key;
    const char *pattern;
};
constexpr AvdField kAvdFields[] = {
    {"displayName", "avd.ini.displayname", R"([^\r\n=]{1,80})"},
    {"cores", "hw.cpu.ncore", R"([1-9][0-9]?)"},
    {"ramSize", "hw.ramSize", R"([0-9]{2,6}[MG]?)"},
    {"heapSize", "vm.heapSize", R"([0-9]{2,5}[MG]?)"},
    {"dataPartition", "disk.dataPartition.size", R"([0-9]+[KMG]?)"},
    {"gpuMode", "hw.gpu.mode", R"(auto|host|swiftshader_indirect|angle_indirect|guest|off)"},
    {"keyboard", "hw.keyboard", R"(yes|no)"},
    {"coldBoot", "fastboot.forceColdBoot", R"(yes|no)"},
    {"orientation", "hw.initialOrientation", R"(portrait|landscape)"},
    {"cameraFront", "hw.camera.front", R"(none|emulated|webcam[0-9])"},
    {"cameraBack", "hw.camera.back", R"(none|emulated|virtualscene|webcam[0-9])"},
    {"netSpeed", "runtime.network.speed", R"(full|lte|hsdpa|umts|edge|gprs|hscsd|gsm)"},
    {"netLatency", "runtime.network.latency", R"(none|umts|edge|gprs)"},
    {"sdCard", "hw.sdCard", R"(yes|no)"},
    {"preferredAbi", "abi.type.preferred", R"(x86|x86_64|armeabi-v7a|arm64-v8a)"},
};
} // namespace

QVariantMap AvdManager::avdConfig(const QString &name) const
{
    QVariantMap result;
    QFile config(avdPathFor(name) + QStringLiteral("/config.ini"));
    if (!config.open(QIODevice::ReadOnly | QIODevice::Text))
        return result;

    QHash<QString, QString> ini;
    QTextStream in(&config);
    while (!in.atEnd()) {
        const QString line = in.readLine();
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq > 0)
            ini.insert(line.left(eq).trimmed(), line.mid(eq + 1).trimmed());
    }
    for (const AvdField &f : kAvdFields)
        result.insert(QLatin1String(f.name), ini.value(QLatin1String(f.key)));
    // Older AVDs used hw.gpu.enabled without a mode, and hw.heapSize.
    if (result.value(QStringLiteral("gpuMode")).toString().isEmpty())
        result.insert(QStringLiteral("gpuMode"),
                      ini.value(QStringLiteral("hw.gpu.enabled")) == QLatin1String("no")
                          ? QStringLiteral("off") : QStringLiteral("auto"));
    if (result.value(QStringLiteral("heapSize")).toString().isEmpty())
        result.insert(QStringLiteral("heapSize"), ini.value(QStringLiteral("hw.heapSize")));
    // Device frame: skin path when the frame is shown, "" = no frame.
    result.insert(QStringLiteral("skin"),
                  ini.value(QStringLiteral("showDeviceFrame")) == QLatin1String("no")
                          || ini.value(QStringLiteral("skin.path")) == QLatin1String("_no_skin")
                      ? QString() : ini.value(QStringLiteral("skin.path")));
    // Read-only context shown in the dialog header.
    result.insert(QStringLiteral("device"), ini.value(QStringLiteral("hw.device.name")));
    result.insert(QStringLiteral("abi"), ini.value(QStringLiteral("abi.type")));
    result.insert(QStringLiteral("image"),
                  QFileInfo(ini.value(QStringLiteral("image.sysdir.1"))).path());
    return result;
}

bool AvdManager::updateAvdConfig(const QString &name, const QVariantMap &props)
{
    QFile config(avdPathFor(name) + QStringLiteral("/config.ini"));
    if (!config.open(QIODevice::ReadOnly | QIODevice::Text)) {
        m_log->error(tr("Could not open config.ini for AVD '%1'.").arg(name));
        return false;
    }
    QStringList lines = QString::fromUtf8(config.readAll()).split(QLatin1Char('\n'));
    config.close();
    while (!lines.isEmpty() && lines.last().isEmpty())
        lines.removeLast();

    auto setKey = [&lines](const QString &key, const QString &value) {
        const QString prefix = key + QLatin1Char('=');
        for (QString &line : lines) {
            if (line.startsWith(prefix) || line.startsWith(key + QStringLiteral(" ="))) {
                line = prefix + value;
                return;
            }
        }
        lines << prefix + value;
    };

    for (const AvdField &f : kAvdFields) {
        const QString value = props.value(QLatin1String(f.name)).toString().trimmed();
        if (value.isEmpty())
            continue;
        const QRegularExpression re(QStringLiteral("^(?:%1)$").arg(QLatin1String(f.pattern)));
        if (!re.match(value).hasMatch()) {
            m_log->warning(tr("Ignored invalid value '%1' for %2.").arg(value, QLatin1String(f.key)));
            continue;
        }
        setKey(QLatin1String(f.key), value);
        if (qstrcmp(f.key, "hw.gpu.mode") == 0)
            setKey(QStringLiteral("hw.gpu.enabled"),
                   value == QLatin1String("off") ? QStringLiteral("no") : QStringLiteral("yes"));
    }

    if (props.contains(QStringLiteral("skin"))) {
        const QString skin = props.value(QStringLiteral("skin")).toString();
        if (skin.isEmpty()) {
            setKey(QStringLiteral("showDeviceFrame"), QStringLiteral("no"));
        } else if (isSkinDir(skin) && !skin.contains(QLatin1Char('\n'))) {
            setKey(QStringLiteral("skin.name"), QFileInfo(skin).fileName());
            setKey(QStringLiteral("skin.path"), QDir::cleanPath(skin));
            setKey(QStringLiteral("skin.dynamic"), QStringLiteral("yes"));
            setKey(QStringLiteral("showDeviceFrame"), QStringLiteral("yes"));
        } else {
            m_log->warning(tr("Ignored invalid device frame: %1").arg(skin));
        }
    }

    if (!config.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)
        || config.write((lines.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8()) < 0) {
        m_log->error(tr("Failed to write config.ini for AVD '%1'.").arg(name));
        return false;
    }
    config.close();
    m_log->info(tr("AVD '%1' configuration updated.").arg(name));
    scanAvds();
    return true;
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
            // Frame and hardware options go to config.ini (avdmanager
            // --skin only knows platform skins by name).
            if (!m_createConfig.isEmpty())
                updateAvdConfig(name, m_createConfig);
            scanAvds();
        } else {
            m_log->error(tr("Failed to create AVD '%1' (exit %2).").arg(name).arg(exitCode));
        }
        m_createConfig.clear();
    }
}
