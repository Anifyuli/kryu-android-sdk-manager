# Kryu — Android SDK Manager

Aplikasi desktop **Qt 6 + QML** (UI bergaya Material 3) untuk memasang dan mengelola
**Android SDK, system image, dan emulator (AVD)** tanpa perlu memasang Android Studio.
Aplikasi ini sekaligus mengatur environment pengembangan Android (`ANDROID_HOME`,
`ANDROID_SDK_ROOT`, `JAVA_HOME`, `PATH`) untuk project native (Kotlin/Java) maupun
Flutter dan React Native.

## Fitur

- **Dashboard** — status command-line tools, Java, AVD, dan toolchain
- **SDK Packages** — install / uninstall / update paket via `sdkmanager`,
  auto-accept lisensi, download & extract command-line tools ke lokasi
  SDK custom (URL default per-OS: Linux/Windows/macOS)
- **Sumber tools** — mode *Kryu* (tools dikelola di dalam SDK path) atau
  *System* (pakai `sdkmanager`/`avdmanager`/`emulator`/`adb` dari PATH,
  mis. paket `android-tools` distro)
- **Emulators (AVD)** — buat, hapus, dan jalankan emulator via `avdmanager` + `emulator`
- **Environment** — tulis blok environment terkelola ke profil `~/.bashrc`,
  `~/.zshrc`, `~/.config/fish/config.fish`, dan PowerShell profile
- **Tools** — deteksi `adb`, `sdkmanager`, `avdmanager`, `emulator`, `java`,
  `gradle`, `flutter`, `dart`, `node`, `npm`
- **Logs & Settings** — log aktivitas, SDK path, Java home, tema
  (sistem/terang/gelap), font UI, sumber tools, URL unduhan command-line tools
- **Tema** — mengikuti warna aksen sistem (palette highlight) dan mode gelap/terang OS

## Prasyarat Development

Semua platform membutuhkan **Qt 6.5+** (diuji dengan Qt 6.8/6.12) dan **CMake 3.21+**
dengan compiler C++20.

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

### Windows

1. Install [Qt Online Installer](https://www.qt.io/download-qt-installer) —
   pilih **Qt 6.x** dengan komponen *Qt Quick 3D* tidak wajib, yang penting:
   `Qt Quick`, `Qt Quick Controls`, `Qt Quick Dialogs`, `Qt SVG`, `Qt Network`
   untuk toolchain **MSVC 2022 64-bit**.
2. Install **Visual Studio 2022** ( workload *Desktop development with C++* )
   atau **MinGW 13 64-bit**.
3. Install **CMake** ≥ 3.21 dan **Ninja**.

### macOS

```bash
# via Homebrew
brew install qt cmake ninja
```

Atau instal Qt via Qt Online Installer seperti di atas.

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

> **Debug QML**: jalankan dengan `QT_FORCE_STDERR_LOGGING=1` (Linux) atau
> `-qmljsdebugger=host:port` untuk melihat error binding QML di console.

## Struktur Proyek

```
├── CMakeLists.txt                     # Build + qt_add_qml_module + CPack (DEB)
├── kryu-android-sdk-manager.spec      # Spec RPM untuk Fedora Copr
├── resources.qrc                      # Icon + font di resource Qt
├── .github/workflows/                 # release.yml (exe/dmg/deb), copr.yml (RPM)
├── resources/
│   ├── desktop/                       # File .desktop (install ke applications/)
│   │   └── kryu-android-sdk-manager.desktop
│   ├── icons/kryu.svg                 # Icon aplikasi (window icon via QRC)
│   └── fonts/MaterialIcons-Regular.ttf# Font ikon Material (nav & UI)
├── src/
│   ├── main.cpp                       # QQmlApplicationEngine + context properties
│   └── backend/                       # Class C++ QObject (lihat detail di bawah)
│       ├── commandrunner.*            # Async QProcess wrapper (satu per satu)
│       ├── appsettings.*              # QSettings (sdkPath, javaHome, tema, URL)
│       ├── logmodel.*                 # Model log untuk halaman Logs
│       ├── sdkmanager.*               # Wrapper `sdkmanager` CLI
│       ├── avdmanager.*               # Wrapper `avdmanager` + `emulator`
│       ├── envmanager.*               # Generator & writer env vars ke shell profile
│       └── tooldetector.*             # Deteksi tool di PATH & SDK
└── qml/
    ├── Main.qml                       # Window + side navigation + status bar
    ├── Theme.qml                      # Singleton token Material 3 (aksen = warna sistem)
    ├── AppState.qml                   # Singleton state UI (halaman aktif)
    ├── components/                    # MButton, MCard, MTextField, MListItem,
    │                                  #   MSegmented, MChip, MDivider
    └── pages/                         # Dashboard, SdkPackages, Avd, Environment,
                                       #   Tools, Logs, Settings
```

## Arsitektur

- **Backend C++** mengekspos class `QObject` sebagai *context property* ke QML:
  `sdkManager`, `avdManager`, `envManager`, `toolDetector`, `appSettings`,
  `logModel`, `commandRunner`. QML memanggil `Q_INVOKABLE` dan membaca
  `Q_PROPERTY` — tidak ada bridge JSON/IPC.
- **`CommandRunner`** menjalankan SATU proses eksternal dalam satu waktu.
  Semua operasi `sdkmanager`/`avdmanager` mengantre lewat properti `busy`.
- **`SdkManager`** mem-parse output `sdkmanager --list` menjadi tiga daftar
  (`installed`, `available`, `updates`). Flow install: `--licenses` (auto-`y`)
  → install → refresh.
- **`EnvManager`** menulis blok di antara marker
  `# >>> kryu-android-sdk-manager >>>` … `# <<< … <<<` sehingga aman
  ditulis ulang tanpa merusak isi profile.
- **`Theme`** singleton membaca `Qt.styleHints.colorScheme` untuk dark mode dan
  `systemAccent` (diinject dari `QPalette::highlight` di `main.cpp`) untuk warna
  aksen — jadi aplikasi mengikuti warna aksen OS secara otomatis.

### Konvensi QML

- Semua tipe komponen berada dalam **satu module `Kryu`** (flat namespace di
  `qmldir`, file tetap di subdirektori `components/` & `pages/`). Import yang
  benar: `import Kryu` — **bukan** `Kryu.components`/`Kryu.pages`.
- `Theme` dan `AppState` adalah singleton — daftarkan di
  `set_source_files_properties(... QT_QML_SINGLETON_TYPE TRUE)` **sebelum**
  `qt_add_qml_module`.
- Komponen custom memakai prefix `M` (MButton, MCard, dst). Styling manual via
  token `Theme.*` — Quick Controls hanya dipakai untuk primitif
  (`ComboBox`, `CheckBox`, `Dialog`, `ScrollBar`, `FolderDialog`).

## Menambah Fitur

**Backend baru** (contoh: manajer Gradle):

1. Buat `src/backend/gradlemanager.h/.cpp` — `QObject` + `Q_OBJECT`,
   `Q_PROPERTY` untuk state, `Q_INVOKABLE` untuk aksi.
2. Daftarkan file di `qt_add_executable` pada `CMakeLists.txt`.
3. Di `main.cpp`: instantiate dan `context->setContextProperty("gradleManager", &obj)`.
4. Pakai dari QML: `gradleManager.refresh()` dsb.

**Halaman QML baru**:

1. Buat `qml/pages/NamaPage.qml` (`Item`/`Rectangle` root).
2. Tambahkan ke `QML_FILES` di `CMakeLists.txt`.
3. Tambahkan entry di `navItems` + `StackLayout` di `qml/Main.qml`, dan
   atur `AppState.currentPage`.

**Menjalankan perintah shell**: pakai `commandRunner.runShell("...")` untuk
pipe/quoting, atau `commandRunner.run(program, args)` untuk argumen array.
Selalu cek `commandRunner.busy` sebelum memulai aksi baru.

## Packaging & CI

GitHub Actions tersedia di `.github/workflows/`:

| Workflow | Trigger | Hasil |
|---|---|---|
| `release.yml` | tag `v*` / manual | Windows `.zip` (exe + Qt DLL via `windeployqt`), macOS `.dmg`, Debian `.deb` (CPack) |
| `copr.yml` | tag `v*` / manual | Build SRPM di container Fedora → upload ke **Fedora Copr** untuk build RPM |

### Build RPM via Copr

1. Buat project Copr (`copr-cli` atau web) lalu siapkan secrets GitHub:
   `COPR_USERNAME`, `COPR_TOKEN`, `COPR_PROJECT` (mis. `user/kryu-android-sdk-manager`).
2. Opsional: repository variable `COPR_CHROOTS` (mis. `fedora-41-x86_64 fedora-42-x86_64`).
3. Push tag `v*` — workflow membuat tarball sumber, `rpmbuild -bs`, lalu
   `copr-cli build --nowait`.

Spec ada di `kryu-android-sdk-manager.spec`. BuildRequires:
`qt6-qtbase-devel`, `qt6-qtdeclarative-devel`, `qt6-qtsvg-devel`, `cmake`.

## Troubleshooting

- **"module Kryu is not installed"** — pastikan `qt_add_qml_module` di CMake dan
  `engine.loadFromModule("Kryu", "Main")` di `main.cpp` cocok.
- **Binding loop / undefined Theme** — cek `qmldir` hasil build
  (`build/Kryu/qmldir`) mengandung baris `singleton Theme ...`.
- **sdkmanager lambat/hang** — lisensi ditangani otomatis; jika proxy
  diperlukan, set `HTTPS_PROXY` sebelum menjalankan aplikasi.
- **Emulator gagal start** — install paket `emulator` dan system image dulu
  lewat menu SDK Packages.

## Lisensi

MIT (sesuaikan dengan kebutuhan proyek Anda).
