<p align="center">
  <img src="resources/icons/png/kryu-128.png" width="96" alt="Kryu icon">
</p>

<h1 align="center">Kryu: SDK Manager for Android</h1>

<p align="center">
  Manage the Android SDK, emulators and devices without Android Studio.<br>
  Qt 6 · QML · Linux, Windows, macOS
</p>

<p align="center">
  <a href="https://github.com/Anifyuli/kryu-android-sdk-manager/releases/latest"><img alt="Release" src="https://img.shields.io/github/v/release/Anifyuli/kryu-android-sdk-manager?logo=github"></a>
  <a href="https://copr.fedorainfracloud.org/coprs/anifyuliansyah/kryu-android-sdk-manager/"><img alt="Copr version" src="https://img.shields.io/badge/dynamic/json?url=https%3A%2F%2Fcopr.fedorainfracloud.org%2Fapi_3%2Fpackage%3Fownername%3Danifyuliansyah%26projectname%3Dkryu-android-sdk-manager%26packagename%3Dkryu-android-sdk-manager%26with_latest_succeeded_build%3DTrue&query=%24.builds.latest_succeeded.source_package.version&label=Copr&logo=fedora&color=51a2da"></a>
  <a href="https://build.opensuse.org/package/show/home:shukaku/kryu-android-sdk-manager"><img alt="OBS builds" src="https://img.shields.io/badge/dynamic/xml?url=https%3A%2F%2Fbuild.opensuse.org%2Fprojects%2Fhome%3Ashukaku%2Fpackages%2Fkryu-android-sdk-manager%2Fbadge.svg%3Ftype%3Dpercent&query=%2F%2F*%5Blocal-name()%3D%27text%27%5D%5Blast()%5D&label=OBS&logo=opensuse&color=73ba25"></a>
  <a href="https://flatpark.org/apps/io.github.anifyuli.kryu_android_sdk_manager/"><img alt="FlatPark" src="https://img.shields.io/badge/FlatPark-available-4A90D9?logo=flatpak&logoColor=white"></a>
  <a href="https://github.com/Anifyuli/kryu-android-sdk-manager/actions/workflows/release.yml"><img alt="Release build" src="https://img.shields.io/github/actions/workflow/status/Anifyuli/kryu-android-sdk-manager/release.yml?label=installers&logo=githubactions&logoColor=white"></a>
  <br>
  <img alt="Linux" src="https://img.shields.io/badge/Linux-supported-FCC624?logo=linux&logoColor=black">
  <img alt="Windows" src="https://img.shields.io/badge/Windows-x64%20%7C%20arm64-0078D6?logo=data:image/svg%2bxml;base64,PHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHZpZXdCb3g9IjAgMCAyNCAyNCIgZmlsbD0id2hpdGUiPjxwYXRoIGQ9Ik0wIDBoMTEuNHYxMS40SDB6TTEyLjYgMEgyNHYxMS40SDEyLjZ6TTAgMTIuNmgxMS40VjI0SDB6TTEyLjYgMTIuNkgyNFYyNEgxMi42eiIvPjwvc3ZnPg==">
  <img alt="macOS" src="https://img.shields.io/badge/macOS-universal-000000?logo=apple&logoColor=white">
  <img alt="Qt 6" src="https://img.shields.io/badge/Qt-6-41CD52?logo=qt&logoColor=white">
  <a href="LICENSE"><img alt="License: MIT" src="https://img.shields.io/github/license/Anifyuli/kryu-android-sdk-manager"></a>
</p>

<p align="center"><a href="https://flatpark.org/apps/io.github.anifyuli.kryu_android_sdk_manager/"><img src="https://flatpark.org/badges/get-it-on-flatpark.svg" alt="Get it on FlatPark" height="48"></a></p>

Kryu is a desktop app for installing and managing the **Android SDK, system
images, emulators (AVD) and connected devices**. It is built for people who
write Android apps in Kotlin/Java, Flutter or React Native and want the SDK
without the full IDE. It also sets up `ANDROID_HOME`, `JAVA_HOME` and `PATH`
for your shells.

Kryu works next to Android Studio: it uses the same SDK folder and AVDs and
never changes Studio's own settings.

**Docs:** [How-to guides](docs/howto.md) · [Using the app](docs/gui.md) · [Command line](docs/cli.md) ·
[Changelog](CHANGELOG.md)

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
- English, Spanish, Portuguese (Brazil), Chinese (Simplified), Chinese (Traditional, Taiwan), Japanese,
  Korean and Indonesian: the system language by default, or pick one in
  Settings; it switches without a restart.

## Install

### Packaging status

| Distribution | Status | Source |
|---|---|---|
| Fedora 43–45, EPEL 9–10 | <a href="https://copr.fedorainfracloud.org/coprs/anifyuliansyah/kryu-android-sdk-manager/"><img alt="Copr" src="https://img.shields.io/badge/dynamic/json?url=https%3A%2F%2Fcopr.fedorainfracloud.org%2Fapi_3%2Fpackage%3Fownername%3Danifyuliansyah%26projectname%3Dkryu-android-sdk-manager%26packagename%3Dkryu-android-sdk-manager%26with_latest_succeeded_build%3DTrue&query=%24.builds.latest_succeeded.source_package.version&label=Copr&logo=fedora&color=51a2da"></a> <img alt="Copr build" src="https://copr.fedorainfracloud.org/coprs/anifyuliansyah/kryu-android-sdk-manager/package/kryu-android-sdk-manager/status_image/last_build.png"> | Copr |
| openSUSE Tumbleweed | <a href="https://build.opensuse.org/package/show/home:shukaku/kryu-android-sdk-manager"><img alt="Tumbleweed" src="https://img.shields.io/github/v/tag/Anifyuli/kryu-android-sdk-manager?sort=semver&label=Tumbleweed&logo=opensuse&logoColor=white&color=73BA25"></a> | OBS |
| openSUSE Slowroll | <a href="https://build.opensuse.org/package/show/home:shukaku/kryu-android-sdk-manager"><img alt="Slowroll" src="https://img.shields.io/github/v/tag/Anifyuli/kryu-android-sdk-manager?sort=semver&label=Slowroll&logo=opensuse&logoColor=white&color=73BA25"></a> | OBS |
| openSUSE Leap 16.1 | <a href="https://build.opensuse.org/package/show/home:shukaku/kryu-android-sdk-manager"><img alt="Leap 16.1" src="https://img.shields.io/github/v/tag/Anifyuli/kryu-android-sdk-manager?sort=semver&label=Leap%2016.1&logo=opensuse&logoColor=white&color=73BA25"></a> | OBS |
| Debian 13 | <a href="https://build.opensuse.org/package/show/home:shukaku/kryu-android-sdk-manager"><img alt="Debian 13" src="https://img.shields.io/github/v/tag/Anifyuli/kryu-android-sdk-manager?sort=semver&label=Debian%2013&logo=debian&logoColor=white&color=A81D33"></a> | OBS |
| Debian Testing | <a href="https://build.opensuse.org/package/show/home:shukaku/kryu-android-sdk-manager"><img alt="Debian Testing" src="https://img.shields.io/github/v/tag/Anifyuli/kryu-android-sdk-manager?sort=semver&label=Debian%20Testing&logo=debian&logoColor=white&color=A81D33"></a> | OBS |
| Debian Unstable | <a href="https://build.opensuse.org/package/show/home:shukaku/kryu-android-sdk-manager"><img alt="Debian Unstable" src="https://img.shields.io/github/v/tag/Anifyuli/kryu-android-sdk-manager?sort=semver&label=Debian%20Unstable&logo=debian&logoColor=white&color=A81D33"></a> | OBS |
| Ubuntu 26.04 | <a href="https://build.opensuse.org/package/show/home:shukaku/kryu-android-sdk-manager"><img alt="Ubuntu 26.04" src="https://img.shields.io/github/v/tag/Anifyuli/kryu-android-sdk-manager?sort=semver&label=Ubuntu%2026.04&logo=ubuntu&logoColor=white&color=E95420"></a> | OBS |
| Ubuntu 26.10 | <a href="https://build.opensuse.org/package/show/home:shukaku/kryu-android-sdk-manager"><img alt="Ubuntu 26.10" src="https://img.shields.io/github/v/tag/Anifyuli/kryu-android-sdk-manager?sort=semver&label=Ubuntu%2026.10&logo=ubuntu&logoColor=white&color=E95420"></a> | OBS |
| Windows | <a href="https://github.com/Anifyuli/kryu-android-sdk-manager/releases/latest"><img alt="Windows release" src="https://img.shields.io/github/v/release/Anifyuli/kryu-android-sdk-manager?label=Windows&color=0078D6&logo=data:image/svg%2bxml;base64,PHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHZpZXdCb3g9IjAgMCAyNCAyNCIgZmlsbD0id2hpdGUiPjxwYXRoIGQ9Ik0wIDBoMTEuNHYxMS40SDB6TTEyLjYgMEgyNHYxMS40SDEyLjZ6TTAgMTIuNmgxMS40VjI0SDB6TTEyLjYgMTIuNkgyNFYyNEgxMi42eiIvPjwvc3ZnPg=="></a> | GitHub Releases |
| Linux (AppImage) | <a href="https://github.com/Anifyuli/kryu-android-sdk-manager/releases/latest"><img alt="AppImage release" src="https://img.shields.io/github/v/release/Anifyuli/kryu-android-sdk-manager?label=AppImage&color=FCC624&logo=linux&logoColor=black"></a> | GitHub Releases |
| Flatpak | <a href="https://flatpark.org/apps/io.github.anifyuli.kryu_android_sdk_manager/"><img alt="FlatPark" src="https://img.shields.io/badge/FlatPark-available-4A90D9?logo=flatpak&logoColor=white"></a> | [FlatPark](https://flatpark.org/apps/io.github.anifyuli.kryu_android_sdk_manager/) |
| NixOS, Nix (Linux, macOS) | <img alt="Nix flake" src="https://img.shields.io/badge/Nix-flake-5277C3?logo=nixos&logoColor=white"> | This repository's flake |
| macOS | <a href="https://github.com/Anifyuli/kryu-android-sdk-manager/releases/latest"><img alt="macOS release" src="https://img.shields.io/github/v/release/Anifyuli/kryu-android-sdk-manager?label=macOS&color=000000&logo=apple&logoColor=white"></a> <img alt="Downloads" src="https://img.shields.io/github/downloads/Anifyuli/kryu-android-sdk-manager/total"> | GitHub Releases |

OBS builds every repository from the same `master` source, named after the
latest release tag. Build status for all OBS repositories:
<a href="https://build.opensuse.org/package/show/home:shukaku/kryu-android-sdk-manager"><img alt="OBS builds" src="https://img.shields.io/badge/dynamic/xml?url=https%3A%2F%2Fbuild.opensuse.org%2Fprojects%2Fhome%3Ashukaku%2Fpackages%2Fkryu-android-sdk-manager%2Fbadge.svg%3Ftype%3Dpercent&query=%2F%2F*%5Blocal-name()%3D%27text%27%5D%5Blast()%5D&label=OBS&logo=opensuse&color=73ba25"></a>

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

### Other Linux distributions (AppImage)

Arch, Linux Mint, older Ubuntu and anything else: download
`kryu-android-sdk-manager-<version>-x86_64.AppImage` from
[GitHub Releases](https://github.com/Anifyuli/kryu-android-sdk-manager/releases/latest),
then:

```sh
chmod +x kryu-android-sdk-manager-*-x86_64.AppImage
./kryu-android-sdk-manager-*-x86_64.AppImage
```

It carries its own Qt and FFmpeg and needs glibc 2.35 or newer (Ubuntu 22.04
and later). Kryu tells you when a new version is out; download the new
AppImage to update.

### Flatpak

Kryu is on
[FlatPark](https://flatpark.org/apps/io.github.anifyuli.kryu_android_sdk_manager/),
a community Flatpak repository. Add Flathub (for the runtime) and FlatPark
(for Kryu), then install it:

```sh
flatpak remote-add --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak remote-add --if-not-exists flatpark https://dl.flatpark.org/flatpark.flatpakrepo
flatpak install flatpark io.github.anifyuli.kryu_android_sdk_manager
flatpak run io.github.anifyuli.kryu_android_sdk_manager
```

Once FlatPark is added you can also find Kryu in Discover or GNOME Software.
It unpacks the official AppImage and updates with your other Flatpak apps. In
the sandbox Kryu finds only a JDK in your home folder (mise, SDKMAN, `~/.jdks`)
or the one set as Java Home in Settings, uses the SDK's own adb, and plays no
device sound (that needs scrcpy on the host). The command line is
`flatpak run --command=kryu io.github.anifyuli.kryu_android_sdk_manager`.

### NixOS and Nix

The repository is a flake (x86_64/aarch64 Linux, Apple silicon macOS):

```sh
nix run github:Anifyuli/kryu-android-sdk-manager            # try it
nix profile install github:Anifyuli/kryu-android-sdk-manager # install
nix profile upgrade kryu-android-sdk-manager                # update
```

Or declaratively, with the NixOS, nix-darwin or home-manager module:

```nix
# flake.nix
inputs.kryu.url = "github:Anifyuli/kryu-android-sdk-manager";

# configuration.nix (or home.nix with homeModules.default)
imports = [ inputs.kryu.nixosModules.default ];
programs.kryu-android-sdk-manager = {
  enable = true;
  tools = with pkgs; [ jdk21 ];  # on Kryu's PATH only
};
```

On NixOS, the programs the SDK downloads (the emulator, the new sdkmanager)
need `programs.nix-ld`. [The how-to](docs/howto.md#nix-and-nixos-imperative-or-declarative)
has the libraries to list, and what the two builds differ in.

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

With Nix, the flake builds it, or gives a shell with all of the above:

```bash
nix build              # the app, in ./result/bin
nix build .#kryu-android-sdk-manager-managed   # the declarative build
nix develop            # then the cmake commands below
```

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/kryu-android-sdk-manager
```

The Qt Linguist tools are only needed for translations; without them the UI
stays in English. After changing texts, `cmake --build build --target
update_translations` refreshes the `.ts` files in `i18n/` for translators.

Build options (pass with `-D` to the first `cmake` command):

| Option | Default | What it does |
|---|---|---|
| `CMAKE_BUILD_TYPE` | (none) | `Release` for an optimized build, `Debug` while developing. |
| `KRYU_SELF_UPDATE` | `OFF` | Checks GitHub Releases for a new version at start and in **Settings › About**. Windows and macOS builds also download and install it; Linux builds only show a notice (the package manager updates). The release installers and the Copr/OBS packages turn it on. Leave it off for your own builds: they get no check and no notice, and you update with `git pull`. |
| `CMAKE_DISABLE_FIND_PACKAGE_PkgConfig` | `OFF` | `ON` builds without FFmpeg, so mirroring uses screenshots. FFmpeg is also skipped when `libavcodec`/`libswscale` aren't found. |
| `CMAKE_PREFIX_PATH` | (none) | Where Qt is, if not the system Qt (e.g. from the Qt Online Installer). |
| `CMAKE_OSX_ARCHITECTURES` | host | `"arm64;x86_64"` for a universal macOS build. |
| `CMAKE_INSTALL_PREFIX` | `/usr/local` | Where `cmake --install build` puts the app, `kryu`, icons, desktop file and completions. |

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
print them. Progress goes to stderr, so the lists and `--json` on stdout pipe
cleanly. Tab completion for bash, zsh, fish and PowerShell is included.

Every command, option and the completion setup are in
[docs/cli.md](docs/cli.md).

## Development

```
├── src/main.cpp                 # Engine setup, context properties
├── src/cli/main.cpp             # The `kryu` command-line tool
├── src/updater.*                # Update check/install (KRYU_SELF_UPDATE)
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
├── completions/                 # bash, zsh, fish, PowerShell completion for `kryu`
├── docs/                        # How-to (howto.md), app (gui.md), command line (cli.md)
├── debian/ packaging/ *.spec    # Distro packaging
```

- The backends build as a static library shared by the app and `kryu`.
- The backend classes are QML context properties (`sdkManager`, `avdManager`,
  `adbManager`, …): QML calls `Q_INVOKABLE` methods and binds to
  `Q_PROPERTY` values.
- Every QML type lives in one flat `Kryu` module: `import Kryu`.
- Run `kryu-android-sdk-manager --verbose` to print the activity log and QML
  errors to the terminal.
- `scripts/stream-latency.py` starts Kryu and prints mirroring latency and FPS
  each second.

Releases are made by pushing a `v*` tag; see
[packaging/README.md](packaging/README.md) and [CHANGELOG.md](CHANGELOG.md).

## License

Kryu is released under the [MIT License](LICENSE).
The bundled Material Icons fonts are under the
[Apache License 2.0](LICENSES/Apache-2.0.txt); see
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

The app icon is not under the MIT License: it combines a 3D gear by
StoiCreator (IconScout, Digital License) with the Android robot, which is
reproduced or modified from work created and shared by Google and used
according to terms described in the
[Creative Commons 3.0 Attribution License](https://creativecommons.org/licenses/by/3.0/).
See [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) for the icon's sources.

Android is a trademark of Google LLC. Kryu is not affiliated with or endorsed
by Google.
