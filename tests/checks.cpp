// Self-checks for logic that is easy to get wrong and hard to try by hand.
//   cmake --build build --target kryu-checks && ctest --test-dir build
#include "backend/adbmanager.h"
#include "backend/commandrunner.h"
#include "backend/logcatmodel.h"
#include "backend/sdkmanager.h"
#include "backend/qrpairing.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <cstdio>

static int failures = 0;
static void check(bool ok, const char *what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    // `adb mdns services` as adb 37 prints it.
    const QString out = QStringLiteral(
        "List of discovered mdns services\n"
        "adb-R5CR10ABCDE-xYz12\t_adb-tls-connect._tcp\t192.168.1.20:41235\n"
        "kryu-abcd2345\t_adb-tls-pairing._tcp\t192.168.1.20:37099\n"
        "adb-OTHER-q1\t_adb-tls-connect._tcp\t192.168.1.31:40001\n");
    check(QrPairing::findService(out, QStringLiteral("kryu-abcd2345"), QStringLiteral("_adb-tls-pairing._tcp"))
              == QLatin1String("192.168.1.20:37099"), "pairing service by name");
    check(QrPairing::findService(out, QStringLiteral("kryu-other"), QStringLiteral("_adb-tls-pairing._tcp")).isEmpty(),
          "another name is not ours");
    check(QrPairing::findService(out, {}, QStringLiteral("_adb-tls-connect._tcp"), QStringLiteral("192.168.1.31"))
              == QLatin1String("192.168.1.31:40001"), "connect service on the paired host");
    check(QrPairing::findService(out, {}, QStringLiteral("_adb-tls-connect._tcp"), QStringLiteral("192.168.1.99")).isEmpty(),
          "no connect service on another host");
    check(QrPairing::findService(QStringLiteral("List of discovered mdns services\n"), {},
                                 QStringLiteral("_adb-tls-connect._tcp")).isEmpty(), "empty list");
    check(QrPairing::qrDataUrl(QStringLiteral("WIFI:T:ADB;S:x;P:y;;")).startsWith(QLatin1String("data:image/svg+xml;base64,")),
          "QR code as an SVG data URL");

    // `adb logcat -v threadtime` lines.
    LogcatModel::Entry e;
    check(LogcatModel::parseLine(QStringLiteral("12-25 06:42:37.136  2877  2899 D SettingsActivity: Switching to fragment"), &e)
              && e.pid == 2877 && e.level == 1 && e.tag == QLatin1String("SettingsActivity")
              && e.message == QLatin1String("Switching to fragment") && e.time == QLatin1String("12-25 06:42:37.136"),
          "a threadtime line");
    check(LogcatModel::parseLine(QStringLiteral("12-25 06:43:07.787  1874  6492 W Camera2Client( 1874): notifyError: 4"), &e)
              && e.level == 3 && e.tag == QLatin1String("Camera2Client( 1874)") && e.message == QLatin1String("notifyError: 4"),
          "a message with a colon, a tag with a space");
    check(LogcatModel::parseLine(QStringLiteral("12-25 06:43:07.787  1874  6492 E Tag    : "), &e) && e.level == 4
              && e.tag == QLatin1String("Tag") && e.message.isEmpty(), "an empty message, a padded tag");
    check(LogcatModel::parseLine(QStringLiteral("12-25 06:43:07.787  1874  6492 A libc: abort"), &e) && e.level == 5,
          "Assert counts as Fatal");
    check(!LogcatModel::parseLine(QStringLiteral("--------- beginning of main"), &e), "a buffer header is no line");

    if (failures == 0)
        std::puts("all checks passed");
    // Emulator console commands the extended controls may send.
    const auto allowed = [](std::initializer_list<const char *> words) {
        QStringList l;
        for (const char *w : words) l << QString::fromUtf8(w);
        return AdbManager::emuCommandAllowed(l);
    };
    check(allowed({"geo", "fix", "106.8", "-6.1"}), "geo fix allowed");
    check(allowed({"sms", "send", "5551234", "hello there"}), "sms with spaces allowed");
    check(!allowed({"sms", "send", "5551234", "hi\nkill"}), "line break can't start another command");
    check(!allowed({"kill"}), "kill refused");
    check(!allowed({"avd", "stop"}), "avd stop refused");
    check(allowed({"avd", "snapshot", "save", "before_test-1"}), "snapshot save allowed");
    check(!allowed({"avd", "snapshot", "save", "../x"}), "snapshot name with a slash refused");
    check(allowed({"avd", "snapshot", "list"}), "snapshot list allowed");
    check(!allowed({"avd", "snapshot", "pull", "x"}), "snapshot pull refused");
    check(!allowed({"power", "ac", ""}), "empty word refused");

    // SDK cleaner.
    {
        const QVariantList c = SdkManager::cleanupCandidatesFor(
            {QStringLiteral("system-images;android-34;google_apis;x86_64"),
             QStringLiteral("system-images;android-35;google_apis_playstore;x86_64"),
             QStringLiteral("build-tools;33.0.2"), QStringLiteral("build-tools;35.0.0"),
             QStringLiteral("build-tools;36.0.0-rc1"), QStringLiteral("build-tools;34.0.0"),
             QStringLiteral("ndk;26.1.10909125"), QStringLiteral("ndk;27.0.12077973"),
             QStringLiteral("cmake;3.22.1"), QStringLiteral("platform-tools"), QStringLiteral("platforms;android-34")},
            {QStringLiteral("system-images/android-34/google_apis/x86_64/")});
        QStringList paths;
        for (const QVariant &v : c) paths << v.toMap().value(QStringLiteral("path")).toString();
        check(paths == QStringList({QStringLiteral("build-tools;33.0.2"), QStringLiteral("build-tools;34.0.0"),
                                    QStringLiteral("ndk;26.1.10909125"),
                                    QStringLiteral("system-images;android-35;google_apis_playstore;x86_64")}),
              "cleaner: unused image, older build-tools/ndk; the newest stable, newer previews and the used image stay");
        check(SdkManager::cleanupCandidatesFor({QStringLiteral("build-tools;36.0.0-rc1")}, {}).isEmpty(),
              "cleaner: previews alone stay");
        check(SdkManager::cleanupCandidatesFor({QStringLiteral("system-images;android-34;default;arm64-v8a")},
                                               {QStringLiteral("C:\\Users\\x\\sdk\\system-images\\android-34\\default\\arm64-v8a\\")}).isEmpty(),
              "cleaner: an absolute Windows sysdir still counts as used");
    }

#ifndef Q_OS_WIN
    // A UTF-8 character cut between two reads still arrives whole: "記" is
    // E8 A8 98, written as E8, a pause, then A8 98.
    {
        CommandRunner runner;
        QString streamed;
        QObject::connect(&runner, &CommandRunner::outputReceived, [&](const QString &t) { streamed += t; });
        QEventLoop loop;
        QObject::connect(&runner, &CommandRunner::commandFinished, &loop, &QEventLoop::quit);
        runner.runShell(QStringLiteral("printf '\\350'; sleep 0.3; printf '\\250\\230'"));
        loop.exec();
        check(streamed == QString::fromUtf8("\xe8\xa8\x98"), "a character split between reads is decoded whole");
    }
#endif

    return failures == 0 ? 0 : 1;
}
