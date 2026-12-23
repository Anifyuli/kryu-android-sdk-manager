#include "systeminfo.h"

#ifdef __GLIBC__
#include <malloc.h>
#endif

#include "appsettings.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QRegularExpression>
#include <QScreen>
#include <QStorageInfo>
#include <QSysInfo>
#include <QThread>

#ifdef Q_OS_WIN
#include <QSettings>
#include <windows.h>
#endif

#ifdef Q_OS_MACOS
#include <mach/mach.h>
#endif

namespace {
QString readText(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly | QIODevice::Text) ? QString::fromUtf8(f.readAll()) : QString();
}

QString firstMatch(const QString &text, const QString &pattern)
{
    return QRegularExpression(pattern, QRegularExpression::MultilineOption).match(text).captured(1).trimmed();
}

#ifdef Q_OS_MACOS
QString sysctl(const QString &key)
{
    QProcess p;
    p.start(QStringLiteral("sysctl"), {QStringLiteral("-n"), key});
    p.waitForFinished(2000);
    return QString::fromUtf8(p.readAllStandardOutput()).trimmed();
}
#endif

QString cpuModel()
{
#if defined(Q_OS_LINUX)
    const QString info = readText(QStringLiteral("/proc/cpuinfo"));
    QString model = firstMatch(info, QStringLiteral("^model name\\s*:\\s*(.+)$"));
    if (model.isEmpty()) // ARM boards
        model = firstMatch(info, QStringLiteral("^(?:Hardware|Model)\\s*:\\s*(.+)$"));
    return model;
#elif defined(Q_OS_MACOS)
    return sysctl(QStringLiteral("machdep.cpu.brand_string"));
#elif defined(Q_OS_WIN)
    return QSettings(QStringLiteral("HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0"),
                     QSettings::NativeFormat).value(QStringLiteral("ProcessorNameString")).toString().trimmed();
#else
    return {};
#endif
}

qint64 totalRamBytes()
{
#if defined(Q_OS_LINUX)
    return firstMatch(readText(QStringLiteral("/proc/meminfo")), QStringLiteral("^MemTotal:\\s*(\\d+)")).toLongLong() * 1024;
#elif defined(Q_OS_MACOS)
    return sysctl(QStringLiteral("hw.memsize")).toLongLong();
#elif defined(Q_OS_WIN)
    MEMORYSTATUSEX status;
    status.dwLength = sizeof(status);
    return GlobalMemoryStatusEx(&status) ? qint64(status.ullTotalPhys) : 0;
#else
    return 0;
#endif
}

qint64 availableRamBytes()
{
#if defined(Q_OS_LINUX)
    return firstMatch(readText(QStringLiteral("/proc/meminfo")), QStringLiteral("^MemAvailable:\\s*(\\d+)")).toLongLong() * 1024;
#elif defined(Q_OS_WIN)
    MEMORYSTATUSEX status;
    status.dwLength = sizeof(status);
    return GlobalMemoryStatusEx(&status) ? qint64(status.ullAvailPhys) : 0;
#elif defined(Q_OS_MACOS)
    // Same idea as Activity Monitor: free + inactive + purgeable pages are
    // reclaimable without swapping.
    vm_statistics64_data_t vm;
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    vm_size_t pageSize = 0;
    if (host_page_size(mach_host_self(), &pageSize) != KERN_SUCCESS
        || host_statistics64(mach_host_self(), HOST_VM_INFO64, reinterpret_cast<host_info64_t>(&vm), &count) != KERN_SUCCESS)
        return 0;
    return qint64(vm.free_count + vm.inactive_count + vm.purgeable_count) * qint64(pageSize);
#else
    return 0;
#endif
}

// GPU names from sysfs PCI ids + the hwdata database (Linux only).
QStringList gpus()
{
    QStringList out;
#ifdef Q_OS_LINUX
    const QString ids = readText(QStringLiteral("/usr/share/hwdata/pci.ids")).isEmpty()
                            ? readText(QStringLiteral("/usr/share/misc/pci.ids"))
                            : readText(QStringLiteral("/usr/share/hwdata/pci.ids"));
    const QDir drm(QStringLiteral("/sys/class/drm"));
    for (const QString &card : drm.entryList({QStringLiteral("card[0-9]")}, QDir::Dirs | QDir::System)) {
        const QString dev = drm.absoluteFilePath(card) + QStringLiteral("/device/");
        const QString vendor = readText(dev + QStringLiteral("vendor")).trimmed().mid(2);
        const QString device = readText(dev + QStringLiteral("device")).trimmed().mid(2);
        if (vendor.isEmpty())
            continue;
        // pci.ids: "vvvv  Vendor" at column 0, "\tdddd  Device" below it.
        QString vendorName, deviceName;
        const int v = ids.indexOf(QRegularExpression(QStringLiteral("^%1  ").arg(vendor),
                                                     QRegularExpression::MultilineOption));
        if (v >= 0) {
            vendorName = ids.mid(v + 6, ids.indexOf(QLatin1Char('\n'), v) - v - 6);
            const QRegularExpression devRe(QStringLiteral("^\\t%1  (.+)$").arg(device),
                                           QRegularExpression::MultilineOption);
            // Only search inside this vendor's block.
            const int next = ids.indexOf(QRegularExpression(QStringLiteral("^[0-9a-f]{4}  "),
                                                            QRegularExpression::MultilineOption), v + 1);
            const QRegularExpressionMatch m = devRe.match(ids.mid(v, next > v ? next - v : -1));
            deviceName = m.captured(1).trimmed();
        }
        QString name = deviceName.isEmpty() ? vendorName : deviceName;
        // "Cezanne [Radeon Vega Series / ...]" -> bracket part is the marketing name.
        const QString bracket = firstMatch(name, QStringLiteral("\\[(.+)\\]"));
        if (!bracket.isEmpty())
            name = bracket;
        if (!vendorName.isEmpty() && !name.startsWith(vendorName.section(QLatin1Char(' '), 0, 0)))
            name = vendorName.section(QLatin1Char(' '), 0, 0).remove(QLatin1Char(',')) + QLatin1Char(' ') + name;
        if (!name.isEmpty() && !out.contains(name))
            out << name;
    }
#elif defined(Q_OS_WIN)
    // Display adapter class: one numbered subkey per adapter with DriverDesc.
    QSettings cls(QStringLiteral("HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\Class\\"
                                 "{4d36e968-e325-11ce-bfc1-08002be10318}"), QSettings::NativeFormat);
    for (const QString &key : cls.childGroups()) {
        const QString name = cls.value(key + QStringLiteral("/DriverDesc")).toString().trimmed();
        if (!name.isEmpty() && !name.contains(QLatin1String("Basic Display")) && !out.contains(name))
            out << name;
    }
#elif defined(Q_OS_MACOS)
    QProcess p;
    p.start(QStringLiteral("system_profiler"), {QStringLiteral("SPDisplaysDataType")});
    p.waitForFinished(5000);
    const QString text = QString::fromUtf8(p.readAllStandardOutput());
    QRegularExpressionMatchIterator it = QRegularExpression(QStringLiteral("Chipset Model:\\s*(.+)")).globalMatch(text);
    while (it.hasNext()) {
        const QString name = it.next().captured(1).trimmed();
        if (!out.contains(name))
            out << name;
    }
#endif
    return out;
}

// Emulator hardware acceleration status.
QVariantMap acceleration()
{
#if defined(Q_OS_LINUX)
    const QFileInfo kvm(QStringLiteral("/dev/kvm"));
    const bool cpuFlag = readText(QStringLiteral("/proc/cpuinfo")).contains(QRegularExpression(QStringLiteral("\\b(vmx|svm)\\b")));
    if (!kvm.exists())
        return {{"ok", false}, {"label", QObject::tr("KVM not available")},
                {"hint", cpuFlag ? QObject::tr("Load the kvm module (kvm_intel or kvm_amd).")
                                 : QObject::tr("Virtualization (VT-x/AMD-V) is off: turn it on in the firmware (BIOS/UEFI) settings.")}};
    if (!kvm.isReadable() || !kvm.isWritable())
        return {{"ok", false}, {"label", QObject::tr("KVM: no permission")},
                {"hint", QObject::tr("Add your user to the 'kvm' group, then log in again.")}};
    return {{"ok", true}, {"label", QObject::tr("KVM ready")}, {"hint", QString()}};
#elif defined(Q_OS_MACOS)
    return {{"ok", true}, {"label", QObject::tr("Hypervisor.framework")}, {"hint", QString()}};
#elif defined(Q_OS_WIN)
    // Not probed: reported as unverified rather than claiming it works.
    return {{"ok", false}, {"label", QObject::tr("WHPX / AEHD (not verified)")},
            {"hint", QObject::tr("Enable Windows Hypervisor Platform, or install the Android Emulator hypervisor driver (AEHD).")}};
#else
    return {{"ok", false}, {"label", QObject::tr("Unknown")}, {"hint", QString()}};
#endif
}
} // namespace

SystemInfo::SystemInfo(AppSettings *settings, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
{
    connect(m_settings, &AppSettings::sdkPathChanged, this, &SystemInfo::refresh);
    refresh();
}

QVariantMap SystemInfo::info() const { return m_info; }

void SystemInfo::setRenderGpu(const QString &name)
{
    // Driver strings: "AMD Radeon 680M (radeonsi, rembrandt, ACO, DRM 3.61)",
    // "NVIDIA GeForce RTX 3050/PCIe/SSE2", "Mesa Intel(R) UHD Graphics 620 (KBL GT2)".
    QString n = name.section(QLatin1Char('/'), 0, 0);
    if (!n.startsWith(QLatin1String("llvmpipe")))
        n = n.section(QStringLiteral(" ("), 0, 0);
    n.remove(QStringLiteral("(R)")).remove(QStringLiteral("(TM)"));
    if (n.startsWith(QLatin1String("Mesa ")))
        n = n.mid(5);
    m_renderGpu = n.simplified();
    m_info[QStringLiteral("renderGpu")] = m_renderGpu;
    emit changed();
}

void SystemInfo::releaseMemory()
{
#ifdef __GLIBC__
    malloc_trim(0);
#endif
    // Windows and macOS allocators return large free blocks by themselves.
}

void SystemInfo::refresh()
{
    QVariantMap i;
    i[QStringLiteral("os")] = QSysInfo::prettyProductName();
    i[QStringLiteral("kernel")] = QSysInfo::kernelType() + QLatin1Char(' ') + QSysInfo::kernelVersion();
    i[QStringLiteral("arch")] = QSysInfo::currentCpuArchitecture();
    i[QStringLiteral("hostname")] = QSysInfo::machineHostName();
    i[QStringLiteral("cpu")] = cpuModel();
    i[QStringLiteral("threads")] = QThread::idealThreadCount();
    i[QStringLiteral("ramTotal")] = double(totalRamBytes());
    i[QStringLiteral("ramAvailable")] = double(availableRamBytes());
    i[QStringLiteral("gpus")] = gpus();
    i[QStringLiteral("renderGpu")] = m_renderGpu;
    i[QStringLiteral("qt")] = QString::fromLatin1(qVersion());

    QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").replace(QLatin1Char(':'), QStringLiteral(" / "));
    const QString session = qEnvironmentVariable("XDG_SESSION_TYPE");
    if (!session.isEmpty())
        desktop += (desktop.isEmpty() ? QString() : QStringLiteral(" · ")) + session.at(0).toUpper() + session.mid(1);
#if defined(Q_OS_MACOS)
    desktop = QStringLiteral("Aqua");
#elif defined(Q_OS_WIN)
    desktop = QStringLiteral("Windows Shell");
#endif
    i[QStringLiteral("desktop")] = desktop;
    if (const QScreen *screen = QGuiApplication::primaryScreen())
        i[QStringLiteral("display")] = QStringLiteral("%1 × %2 @ %3×")
                                           .arg(qRound(screen->size().width() * screen->devicePixelRatio()))
                                           .arg(qRound(screen->size().height() * screen->devicePixelRatio()))
                                           .arg(screen->devicePixelRatio());

    // Disk of the SDK location (nearest existing parent if not created yet).
    QString path = m_settings->sdkPath();
    while (!path.isEmpty() && !QFileInfo::exists(path))
        path = QFileInfo(path).path();
    const QStorageInfo disk(path.isEmpty() ? QDir::homePath() : path);
    i[QStringLiteral("diskTotal")] = double(disk.bytesTotal());
    i[QStringLiteral("diskFree")] = double(disk.bytesAvailable());
    i[QStringLiteral("diskName")] = disk.rootPath();

    i[QStringLiteral("accel")] = acceleration();
    m_info = i;
    emit changed();
    checkAcceleration();
}

// The emulator's own check (KVM, WHPX/AEHD, Hypervisor.framework) replaces
// the quick guess above once it answers. Output: "accel:\n<code>\n<message>\naccel".
void SystemInfo::checkAcceleration()
{
#ifdef Q_OS_WIN
    const QString emulator = m_settings->sdkPath() + QStringLiteral("/emulator/emulator.exe");
#else
    const QString emulator = m_settings->sdkPath() + QStringLiteral("/emulator/emulator");
#endif
    if (m_accelCheck || !QFileInfo::exists(emulator))
        return;
    m_accelCheck = new QProcess(this);
    connect(m_accelCheck, &QProcess::finished, this, [this, p = m_accelCheck.data()] {
        p->deleteLater();
        QStringList lines = QString::fromLocal8Bit(p->readAllStandardOutput()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (QString &l : lines)
            l = l.trimmed();
        lines.removeAll(QStringLiteral("accel:"));
        lines.removeAll(QStringLiteral("accel"));
        if (lines.size() < 2)
            return;
        bool isCode = false;
        const int code = lines.takeFirst().toInt(&isCode);
        if (!isCode)
            return;
        const QString message = lines.join(QLatin1Char(' '));
        QVariantMap accel = m_info.value(QStringLiteral("accel")).toMap();
        const bool ok = code == 0;
        // "KVM (version 12) is installed and usable." -> "KVM ready"
        const QString name = message.section(QLatin1Char(' '), 0, 0).section(QLatin1Char('('), 0, 0);
        accel[QStringLiteral("ok")] = ok;
        accel[QStringLiteral("label")] = ok ? tr("%1 ready").arg(name) : tr("Acceleration not ready");
        accel[QStringLiteral("detail")] = message;
        accel[QStringLiteral("checked")] = true;
        if (ok)
            accel[QStringLiteral("hint")] = QString();
        m_info[QStringLiteral("accel")] = accel;
        emit changed();
    });
    m_accelCheck->start(emulator, {QStringLiteral("-accel-check")});
}
