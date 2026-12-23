# Changelog

All notable changes to Kryu are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
[Semantic Versioning](https://semver.org/).

## [Unreleased]

## [0.4.0] - 2026-12-23

### Added
- Progress panel: downloads, installs, updates and tool installs show what is
  happening, with the percentage and file from `sdkmanager` and how many
  actions wait in the queue. `kryu sdk install`, `update` and `starter` show
  the same progress in the terminal.
- Confirmation before actions that change things: updating, installing and
  removing SDK packages, installing tools, writing shell profiles, rebooting a
  device and deleting an emulator. Each lists what it touches.

### Changed
- Status pills look the same everywhere: green with a check for installed or
  active, amber with an arrow for updates, outlined for not installed.
- SDK Packages: groups with installed packages are tinted and marked with a
  green stripe ("2 of 4 installed"), installed rows too; amber for updates.

### Fixed
- No more `QFSFileEngine::open: No file name specified` warnings when no
  SDK is set up yet.

## [0.3.2] - 2026-12-23

### Fixed
- The installed app failed to start with `Module "Kryu" contains no type
  named "Main"`: it only found its QML module when started from the build
  folder. Affected the Linux packages and the macOS app.

## [0.3.1] - 2026-12-23

### Added
- `kryu sdk starter`: the Starter Pack on the command line. It shows what an
  app needs and why, asks, installs it and creates a first emulator
  (`--yes`, `--no-emulator`, `--json` for the plan only).

## [0.3.0] - 2026-12-23

### Fixed
- `kryu -v` printed the version instead of turning on verbose output; the
  version is now `-V`/`--version`.

### Changed
- The SDK status moved from the bottom bar into the sidebar footer (a dot
  with a tooltip in the icon rail); the bottom bar is gone.
- The app accepts `--verbose`/`-v` (activity log and Qt/QML messages in the
  terminal), `--help` and `--version`/`-V`.
- Sidebar tooltips in the icon rail sit beside the icon in Material 3 style.

### Added
- **Starter Pack**: guided Android SDK setup for beginners. It opens at every
  start until an SDK is set up (and from the Dashboard any time): pick the SDK
  folder, download the command-line tools, then install the packages an app
  needs, each explained in plain words, and create a first emulator.
- Tab completion for `kryu` in bash, zsh, fish and PowerShell, installed with
  the Linux packages. On Windows and macOS, **Environment › Apply** puts `kryu`
  on `PATH` and loads its completion.
- User guides: [docs/gui.md](docs/gui.md) for the app and
  [docs/cli.md](docs/cli.md) for the command line.

## [0.2.1] - 2026-12-23

### Changed
- Shown name is now "Kryu: SDK Manager for Android", following Google's
  brand guidelines. Package names, commands and settings stay the same.
- The app icon's sources and licenses are listed in THIRD-PARTY-NOTICES.md.

## [0.2.0] - 2026-12-23

### Added
- `kryu` command-line tool: `kryu sdk`, `kryu avd` and `kryu devices` for
  scripts and terminals, sharing the app's settings; `--json` for lists.
- The pop-out device window has its own taskbar entry, apart from Kryu, like
  the emulator next to Android Studio.

### Fixed
- Windows: the command-line tools download now unpacks (the build failed on
  MSVC); the `.msi` builds with WiX 5.
- macOS: links with the Xcode 26 SDK.

## [0.1.0] - 2026-12-23

First public release.

### SDK
- Install, remove and update SDK packages through `sdkmanager`, Android
  Studio-style: SDK Platforms and SDK Tools tabs, grouped packages, per-item
  selection, **Update Selected** / **Update All**, automatic license
  acceptance.
- Update channels (Stable, Beta, Dev, Canary) and custom update sites
  (`repositories.cfg`), without changing Android Studio's own settings.
- Download the command-line tools into any SDK location (per-OS URLs), or use
  the tools already on `PATH` (*System* mode).

### Emulators (AVD)
- Studio-style **Create Virtual Device** wizard: device profiles by category
  (phone, tablet, Wear OS, TV, automotive), system images (with
  download), frame, cameras, network, boot, storage, CPU/RAM/heap, graphics,
  keyboard input.
- Edit existing AVDs; device frames from the SDK, Android Studio, imported
  zips/folders and Kryu's own frames.
- Cards show when an emulator is running, with **Start/Stop**; click a card for
  a details sheet (hardware, system, performance, storage, path).

### Devices (ADB)
- List USB, wireless and emulator devices with type icons and details;
  pair (wireless debugging), connect, disconnect and save devices.
- **Screen mirroring** in a device frame using the scrcpy server and FFmpeg
  (around 60 fps, display latency usually under 20 ms), with a screenshot-based
  fallback; touch, swipe, scroll and hardware keys.
- **Floating window** with an emulator-style toolbar: power (hold for the
  power menu), volume, screenshot, zoom, rotate left/right, back/home/recents,
  live latency/FPS meter and a menu with sound, keep awake, scrcpy and more.
- Frames follow the device's rotation; the window stays on screen.
- Optional **sound forwarding** (Android 11+), **Keep Awake** (restores the
  device's settings afterwards), **turn the phone screen off** while mirroring,
  screenshots to `~/Pictures/Kryu`, APK install, reboot modes, ADB console.
- Bundled frames: corner punch-hole, aurora, twin pill, waterdrop, classic,
  tablet (landscape/portrait) and foldable.

### Environment and tools
- Write `ANDROID_HOME`, `ANDROID_SDK_ROOT`, `JAVA_HOME` and `PATH` into bash,
  zsh, fish and PowerShell profiles inside a managed block.
- Detect adb, sdkmanager, avdmanager, emulator, Java, Gradle, Flutter, Dart,
  Node and npm; install missing tools with the system package manager.

### Interface
- Material 3 look that follows the system accent color and light/dark mode;
  collapsible icon-rail sidebar; Kryu's own or the system file chooser.
- Dashboard with machine, SDK and toolchain status (Linux, Windows, macOS).
- English UI with an Indonesian translation.

### Packaging
- Windows (`.msi`, `.zip`) and universal macOS (`.dmg`) builds on GitHub
  Releases; Fedora/EPEL via Copr; openSUSE, Debian and Ubuntu via OBS.

[0.4.0]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.4.0
[0.3.2]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.3.2
[0.3.1]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.3.1
[0.3.0]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.3.0
[0.2.1]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.2.1
[0.2.0]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.2.0
[0.1.0]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.1.0
