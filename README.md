<p align="center">
  <img src="resources/icons/png/kryu-128.png" width="96" alt="Kryu icon">
</p>

<h1 align="center">Kryu — Android SDK Manager</h1>

<p align="center">
  Manage the Android SDK, emulators and devices without Android Studio.<br>
  Qt 6 · QML · Linux, Windows, macOS
</p>

<p align="center">
  <a href="https://github.com/Anifyuli/kryu-android-sdk-manager/releases/latest"><img alt="Release" src="https://img.shields.io/github/v/release/Anifyuli/kryu-android-sdk-manager"></a>
  <a href="https://copr.fedorainfracloud.org/coprs/anifyuliansyah/kryu-android-sdk-manager/"><img alt="Copr" src="https://copr.fedorainfracloud.org/coprs/anifyuliansyah/kryu-android-sdk-manager/package/kryu-android-sdk-manager/status_image/last_build.png"></a>
  <a href="LICENSE"><img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-blue"></a>
</p>

Kryu is a desktop app for installing and managing the **Android SDK, system
images, emulators (AVD) and connected devices**. It is built for people who
write Android apps in Kotlin/Java, Flutter or React Native and want the SDK
without the full IDE. It also sets up `ANDROID_HOME`, `JAVA_HOME` and `PATH`
for your shells.

Kryu works next to Android Studio: it uses the same SDK folder and AVDs and
never changes Studio's own settings.

## Features

**SDK Packages**
- Android Studio-style SDK Platforms and SDK Tools tabs with grouped packages.
- Install, remove and update selected packages, or **Update All**; licenses
  are accepted for you.
- Update channels (Stable → Canary) and custom update sites.
- Downloads the command-line tools into any SDK folder, or uses the tools on
  your `PATH`.

**Emulators**
- A **Create Virtual Device** wizard like Android Studio's: device profiles,
  system images (downloaded on demand), frame, cameras, network, boot mode,
  storage, CPU, RAM and graphics.
- Running state on each card with **Start/Stop**, an edit dialog and a details
  sheet.

**Devices**
- USB, Wi-Fi (pairing code) and emulator devices; save devices you reconnect to
  often.
- **Screen mirroring inside a device frame**, smooth and low-latency (scrcpy
  server + FFmpeg), with touch, scrolling and hardware keys.
- A **floating device window** with an emulator-style toolbar: power (hold for
  the power menu), volume, screenshot, zoom, rotate, back/home/recents and a
  latency/FPS meter.
- Optional sound forwarding, **Keep Awake**, screen-off while mirroring, APK
  install, screenshots, reboot modes and an ADB console.
- Frames from your SDK and Android Studio, plus Kryu's own phone, tablet and
  foldable frames.

**Environment and tools**
- Writes the Android variables into bash, zsh, fish and PowerShell profiles
  inside a block Kryu manages.
- Detects adb, Java, Gradle, Flutter, Dart, Node and npm, and installs what is
  missing with your system's package manager.

**Interface**
- Material 3 design that follows your system accent color and light/dark
  mode; the sidebar folds into an icon rail.
- English and Indonesian.

## Install

### Fedora, RHEL/EPEL (Copr)

```bash
sudo dnf copr enable anifyuliansyah/kryu-android-sdk-manager
sudo dnf install kryu-android-sdk-manager
```

### openSUSE, Debian, Ubuntu (OBS)

Repositories for openSUSE Tumbleweed/Slowroll/Leap 16.1, Debian 13/Testing/
Unstable and Ubuntu 26.04/26.10 are on the
[Open Build Service](https://software.opensuse.org/download.html?project=home%3Ashukaku&package=kryu-android-sdk-manager).
Pick your distribution there for the one-line setup.

### Windows and macOS

Download from
[GitHub Releases](https://github.com/Anifyuli/kryu-android-sdk-manager/releases/latest):
`.msi` or `.zip` for Windows (x64, arm64) and a universal `.dmg` for macOS
(Apple silicon and Intel).

### Optional extras

| For | Install |
|---|---|
| Smooth screen mirroring, device input and sound | [scrcpy](https://github.com/Genymobile/scrcpy) 2.0 or newer |
| Java for the SDK tools | a JDK 17+ (e.g. `java-21-openjdk`) |

Without scrcpy, mirroring falls back to slower screenshots.

## Build from source

You need **Qt 6.5+** (Base, Declarative, SVG), **CMake 3.21+** and a C++20
compiler. FFmpeg's `libavcodec` + `libswscale` are optional; without them,
mirroring uses screenshots.

```bash
# Fedora
sudo dnf install cmake ninja-build gcc-c++ qt6-qtbase-devel qt6-qtdeclarative-devel \
                 qt6-qtsvg-devel qt6-qttools-devel 'pkgconfig(libavcodec)' 'pkgconfig(libswscale)'

# Debian / Ubuntu
sudo apt install cmake ninja-build g++ qt6-base-dev qt6-declarative-dev qt6-svg-dev \
                 qt6-tools-dev libavcodec-dev libswscale-dev pkgconf

# openSUSE
sudo zypper install cmake ninja gcc-c++ qt6-base-devel qt6-declarative-devel \
                    qt6-svg-devel qt6-tools-linguist ffmpeg-7-libavcodec-devel ffmpeg-7-libswscale-devel

# macOS
brew install qt cmake ninja ffmpeg
```

On Windows, install Qt with the Qt Online Installer (MSVC 2022 64-bit) and
Visual Studio 2022.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/kryu-android-sdk-manager
```

The Qt Linguist tools are only needed for translations; without them the UI
stays in English.

## Command line

The `kryu` tool, installed next to the app, uses the same backends and
settings:

```sh
kryu sdk list --updates
kryu sdk install platforms/android-36 build-tools/36.0.0
kryu avd create Pixel --image system-images/android-36/google_apis/x86_64 --device pixel_8
kryu avd start Pixel
kryu devices install app-release.apk -s emulator-5554
kryu devices --json
```

Package and image paths are written as `kryu sdk list` and `kryu avd images`
print them. `kryu --help` lists every command. Progress goes to stderr, so the lists and
`--json` on stdout pipe cleanly.

## Development

```
├── src/main.cpp                 # Engine setup, context properties
├── src/backend/                 # C++ QObjects exposed to QML
│   ├── sdkmanager.*             #   sdkmanager wrapper (lists, install, update)
│   ├── avdmanager.*             #   avdmanager/emulator, AVD config, skins
│   ├── adbmanager.*             #   devices, mirroring (scrcpy + FFmpeg), input
│   ├── envmanager.*             #   shell profile writer
│   ├── tooldetector.*           #   tool detection and system installs
│   ├── systeminfo.*             #   dashboard machine info
│   ├── appsettings.* logmodel.* commandrunner.*
├── qml/Main.qml                 # Window, sidebar, pages
├── qml/Theme.qml AppState.qml   # Singletons: design tokens, UI state
├── qml/components/              # M* controls, FramedScreen, file chooser
├── qml/pages/                   # Dashboard, SDK, AVD (+ wizard), Devices, ...
├── resources/skins/             # Kryu frames (generate.py) 
├── i18n/                        # Translations (Qt Linguist)
├── scripts/stream-latency.py    # Live mirroring latency/FPS report
├── debian/ packaging/ *.spec    # Distro packaging
```

- The backend classes are QML context properties (`sdkManager`, `avdManager`,
  `adbManager`, …): QML calls `Q_INVOKABLE` methods and binds to
  `Q_PROPERTY` values.
- Every QML type lives in one flat `Kryu` module: `import Kryu`.
- Run with `QT_FORCE_STDERR_LOGGING=1` to see QML errors on the console.
- `scripts/stream-latency.py` starts Kryu and prints mirroring latency and FPS
  each second.

Releases are made by pushing a `v*` tag; see
[packaging/README.md](packaging/README.md) and [CHANGELOG.md](CHANGELOG.md).

## License

Kryu is released under the [MIT License](LICENSE).
The bundled Material Icons font is under the
[Apache License 2.0](LICENSES/Apache-2.0.txt); see
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

Android is a trademark of Google LLC. Kryu is not affiliated with or endorsed
by Google.
