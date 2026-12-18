# Kryu — Android SDK Manager

A **Qt 6 + QML** desktop app (Material 3-style UI) for installing and managing
the **Android SDK, system images, and emulators (AVD)** without installing
Android Studio. It also manages the Android development environment
(`ANDROID_HOME`, `ANDROID_SDK_ROOT`, `JAVA_HOME`, `PATH`) for native projects
(Kotlin/Java) as well as Flutter and React Native.

## Features

- **Dashboard** — status of command-line tools, Java, AVDs, and toolchain
- **SDK Packages** — install / uninstall / update packages via `sdkmanager`,
  auto-accept licenses, download & extract command-line tools to a custom
  SDK location (per-OS default URLs: Linux/Windows/macOS)
- **Tools source** — *Kryu* mode (tools managed inside the SDK path) or
  *System* mode (use `sdkmanager`/`avdmanager`/`emulator`/`adb` from `PATH`,
  e.g. the distro `android-tools` package)
- **Emulators (AVD)** — create, delete, and launch emulators via
  `avdmanager` + `emulator`
- **Environment** — write a managed environment block into `~/.bashrc`,
  `~/.zshrc`, `~/.config/fish/config.fish`, and PowerShell profiles
- **Tools** — detect `adb`, `sdkmanager`, `avdmanager`, `emulator`, `java`,
  `gradle`, `flutter`, `dart`, `node`, `npm`
- **Logs & Settings** — activity log, SDK path, Java home, theme
  (system/light/dark), UI font, tools source, command-line tools URL
- **Theme** — follows the system accent color (palette highlight) and the OS
  light/dark mode; UI language follows the system locale (English source,
  Indonesian translation included)

## Development Prerequisites

All platforms require **Qt 6.5+** (tested with Qt 6.8/6.12), **CMake 3.21+**,
and a C++20 compiler.

### Linux (Fedora / RHEL / openSUSE / Debian / Ubuntu)

```bash
# Fedora / RHEL / CentOS Stream
sudo dnf install qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtsvg-devel \
                 cmake ninja-build gcc-c++

# Debian / Ubuntu
sudo apt install qt6-base-dev qt6-declarative-dev qt6-svg-dev \
                 cmake ninja-build g++

# openSUSE
sudo zypper install cmake ninja gcc-c++ qt6-base-devel qt6-declarative-devel \
                    qt6-svg-devel
```

Optional, for rebuilding translations: `qt6-linguist` / `qt6-qttools-devel`
(provides `lupdate`/`lrelease`). Without it the app still builds and simply
ships no `.qm` files (UI stays in English).

### Windows

1. Install the [Qt Online Installer](https://www.qt.io/download-qt-installer) —
   select **Qt 6.x** with the components: `Qt Quick`, `Qt Quick Controls`,
   `Qt Quick Dialogs`, `Qt SVG`, `Qt Network` for the **MSVC 2022 64-bit**
   toolchain.
2. Install **Visual Studio 2022** (*Desktop development with C++* workload)
   or **MinGW 13 64-bit**.
3. Install **CMake** ≥ 3.21 and **Ninja**.

### macOS

```bash
# via Homebrew
brew install qt cmake ninja
```

Or install Qt via the Qt Online Installer as above.

## Build & Run

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build

# Linux / macOS
./build/kryu-android-sdk-manager

# Windows (MSVC)
cmake -S . -B build -G "Visual Studio 17 2022" -DCMAKE_PREFIX_PATH="C:/Qt/6.x.x/msvc2022_64"
cmake --build build --config Release
build\Release\kryu-android-sdk-manager.exe
```

> **Debug QML**: run with `QT_FORCE_STDERR_LOGGING=1` (Linux) or
> `-qmljsdebugger=host:port` to see QML binding errors on the console.

## Project Structure

```
├── CMakeLists.txt                     # Build + qt_add_qml_module + CPack (DEB)
├── kryu-android-sdk-manager.spec      # RPM spec for Fedora Copr
├── resources.qrc                      # Icons + fonts in the Qt resource
├── i18n/kryu_id_ID.ts                 # Indonesian translation (Qt Linguist)
├── .github/workflows/                 # release.yml (exe/dmg/deb), copr.yml (RPM)
├── resources/
│   ├── desktop/                       # .desktop file (installs to applications/)
│   │   └── kryu-android-sdk-manager.desktop
│   ├── icons/kryu.svg                 # App icon (window icon via QRC)
│   └── fonts/MaterialIcons-Regular.ttf# Material icon font (nav & UI)
├── src/
│   ├── main.cpp                       # QQmlApplicationEngine + context properties
│   └── backend/                       # C++ QObject classes (see below)
│       ├── commandrunner.*            # Async QProcess wrapper (one at a time)
│       ├── appsettings.*              # QSettings (sdkPath, javaHome, theme, ...)
│       ├── logmodel.*                 # Log model for the Logs page
│       ├── sdkmanager.*               # `sdkmanager` CLI wrapper
│       ├── avdmanager.*               # `avdmanager` + `emulator` wrapper
│       ├── envmanager.*               # Env var generator & shell profile writer
│       └── tooldetector.*             # Tool detection on PATH & SDK
└── qml/
    ├── Main.qml                       # Window + side navigation + status bar
    ├── Theme.qml                      # Material 3 token singleton (accent = system)
    ├── AppState.qml                   # UI state singleton (active page)
    ├── components/                    # MButton, MCard, MTextField, MListItem,
    │                                  #   MSegmented, MChip, MDivider
    └── pages/                         # Dashboard, SdkPackages, Avd, Environment,
                                       #   Tools, Logs, Settings
```

## Architecture

- **C++ backend** exposes `QObject` classes as *context properties* to QML:
  `sdkManager`, `avdManager`, `envManager`, `toolDetector`, `appSettings`,
  `logModel`, `commandRunner`. QML calls `Q_INVOKABLE` methods and reads
  `Q_PROPERTY` values — no JSON/IPC bridge.
- **`CommandRunner`** runs ONE external process at a time. All
  `sdkmanager`/`avdmanager` operations queue through the `busy` property.
- **`SdkManager`** parses `sdkmanager --list` output into three lists
  (`installed`, `available`, `updates`). Install flow: `--licenses` (auto-`y`)
  → install → refresh.
- **`EnvManager`** writes a block between the markers
  `# >>> kryu-android-sdk-manager >>>` … `# <<< … <<<` so it can be safely
  rewritten without touching the rest of the profile.
- **`Theme`** singleton reads `Qt.styleHints.colorScheme` for dark mode and
  `systemAccent` (injected from `QPalette::highlight` in `main.cpp`) for the
  accent color — the app follows the OS accent color automatically.
- **i18n**: all UI strings go through `qsTr()`/`tr()`; `qt_add_translations`
  compiles `i18n/*.ts` into `:/i18n/*.qm` (with an `lrelease` fallback when
  LinguistTools is unavailable). `main.cpp` installs a `QTranslator` matching
  `QLocale::system().uiLanguages()`.

### QML Conventions

- All component types live in **one flat `Kryu` module** (flat namespace in
  `qmldir`, files still under `components/` & `pages/`). The correct import
  is `import Kryu` — **not** `Kryu.components`/`Kryu.pages`.
- `Theme` and `AppState` are singletons — register them via
  `set_source_files_properties(... QT_QML_SINGLETON_TYPE TRUE)` **before**
  `qt_add_qml_module`.
- Custom components use the `M` prefix (MButton, MCard, etc.). Styling is
  manual via `Theme.*` tokens — Quick Controls is only used for primitives
  (`ComboBox`, `CheckBox`, `Dialog`, `ScrollBar`, `FolderDialog`).

## Adding Features

**New backend** (example: a Gradle manager):

1. Create `src/backend/gradlemanager.h/.cpp` — `QObject` + `Q_OBJECT`,
   `Q_PROPERTY` for state, `Q_INVOKABLE` for actions.
2. Register the files in `qt_add_executable` in `CMakeLists.txt`.
3. In `main.cpp`: instantiate and `context->setContextProperty("gradleManager", &obj)`.
4. Use it from QML: `gradleManager.refresh()` etc.

**New QML page**:

1. Create `qml/pages/NamePage.qml` (`Item`/`Rectangle` root).
2. Add it to `QML_FILES` in `CMakeLists.txt`.
3. Add an entry to `navItems` + `StackLayout` in `qml/Main.qml`, and wire
   `AppState.currentPage`.

**Running shell commands**: use `commandRunner.runShell("...")` for
pipes/quoting, or `commandRunner.run(program, args)` for argument arrays.
Always check `commandRunner.busy` before starting a new action.

## Packaging & CI

GitHub Actions are in `.github/workflows/`:

| Workflow | Trigger | Output |
|---|---|---|
| `release.yml` | `v*` tag / manual | Windows `.zip` (exe + Qt DLLs via `windeployqt`), macOS `.dmg`, Debian `.deb` (CPack) |
| `copr.yml` | `v*` tag / manual | Builds an SRPM in a Fedora container → uploads to **Fedora Copr** for RPM builds |

### Building RPMs via Copr

1. Create a Copr project (`copr-cli` or web) and set the GitHub secrets:
   `COPR_USERNAME`, `COPR_TOKEN`, `COPR_PROJECT` (e.g. `user/kryu-android-sdk-manager`).
2. Optional: repository variable `COPR_CHROOTS` (e.g. `fedora-41-x86_64 fedora-42-x86_64`).
3. Push a `v*` tag — the workflow creates the source tarball, runs
   `rpmbuild -bs`, then `copr-cli build --nowait`.

The spec lives in `kryu-android-sdk-manager.spec`. BuildRequires:
`qt6-qtbase-devel`, `qt6-qtdeclarative-devel`, `qt6-qtsvg-devel`, `cmake`.

## Troubleshooting

- **"module Kryu is not installed"** — make sure `qt_add_qml_module` is in
  CMake and `engine.loadFromModule("Kryu", "Main")` in `main.cpp` match.
- **Binding loop / undefined Theme** — check the generated `qmldir`
  (`build/Kryu/qmldir`) contains the `singleton Theme ...` line.
- **sdkmanager slow/hangs** — licenses are handled automatically; if a proxy
  is required, set `HTTPS_PROXY` before launching the app.
- **Emulator fails to start** — install the `emulator` package and a system
  image first via the SDK Packages page.
- **UI stays in English on an Indonesian system** — the `.qm` is only
  compiled when LinguistTools/`lrelease` is available at build time; install
  `qt6-linguist` and rebuild.

## License

MIT (adjust to your project's needs).
