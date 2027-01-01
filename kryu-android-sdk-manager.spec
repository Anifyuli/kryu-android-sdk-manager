Name:           kryu-android-sdk-manager
Version:        1.2.5
Release:        1%{?snapshot}%{?dist}
Summary:        Android SDK, emulator and device manager without Android Studio

# Kryu is MIT; the bundled Material Icons font is Apache-2.0.
License:        MIT AND Apache-2.0
URL:            https://github.com/Anifyuli/kryu-android-sdk-manager
Source0:        %{url}/archive/v%{version}/%{name}-%{version}.tar.gz

BuildRequires:  cmake
BuildRequires:  gcc-c++
BuildRequires:  ninja-build
BuildRequires:  desktop-file-utils
BuildRequires:  cmake(Qt6Core)
BuildRequires:  cmake(Qt6Gui)
BuildRequires:  cmake(Qt6Widgets)
BuildRequires:  cmake(Qt6Network)
BuildRequires:  cmake(Qt6Qml)
BuildRequires:  cmake(Qt6Quick)
BuildRequires:  cmake(Qt6QuickControls2)
BuildRequires:  cmake(Qt6Svg)
BuildRequires:  cmake(Qt6LinguistTools)
%if 0%{?fedora}
# Smooth screen mirroring; EPEL has no FFmpeg, mirroring then uses screenshots.
BuildRequires:  pkgconfig(libavcodec)
BuildRequires:  pkgconfig(libswscale)
%endif

# QML modules and the SVG image plugin are loaded at runtime.
Requires:       qt6-qtdeclarative%{?_isa}
Requires:       qt6-qtsvg%{?_isa}
Requires:       hicolor-icon-theme
Requires:       unzip
Recommends:     scrcpy
Recommends:     android-tools

%description
Kryu is a Qt 6 desktop application for installing and managing the Android
SDK, system images, emulators (AVD) and connected devices without Android
Studio. It mirrors devices inside device frames, has an emulator-style
floating window, and configures ANDROID_HOME, JAVA_HOME and PATH for shells
so Kotlin, Java, Flutter and React Native projects build right away.

%prep
%autosetup -n %{name}-%{version}

%build
%cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_SKIP_INSTALL_RPATH=ON -DKRYU_SELF_UPDATE=ON
%cmake_build

%install
%cmake_install

%check
desktop-file-validate %{buildroot}%{_datadir}/applications/%{name}.desktop
desktop-file-validate %{buildroot}%{_datadir}/applications/%{name}-device.desktop

%files
%license LICENSE LICENSES/Apache-2.0.txt THIRD-PARTY-NOTICES.md
%doc README.md CHANGELOG.md
%{_bindir}/%{name}
%{_bindir}/kryu
%dir %{_datadir}/bash-completion
%dir %{_datadir}/bash-completion/completions
%{_datadir}/bash-completion/completions/kryu
%dir %{_datadir}/zsh
%dir %{_datadir}/zsh/site-functions
%{_datadir}/zsh/site-functions/_kryu
%dir %{_datadir}/fish
%dir %{_datadir}/fish/vendor_completions.d
%{_datadir}/fish/vendor_completions.d/kryu.fish
%{_datadir}/applications/%{name}.desktop
%{_datadir}/applications/%{name}-device.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png
%{_datadir}/icons/hicolor/scalable/apps/%{name}-device.svg
%{_datadir}/metainfo/io.github.anifyuli.kryu_android_sdk_manager.metainfo.xml

%changelog
* Sat Jan 02 2027 Anifyuli <anifyuliansyah@gmail.com> - 1.2.5-1
- Keyboard and screen reader support for buttons, segmented choices, checkboxes and list items
- Three checkboxes changed nothing when clicked; segmented choices and checkboxes follow their settings
- Non-ASCII command output no longer turns into replacement characters
- No see-through seam at the edge of the device frame

* Fri Jan 01 2027 Anifyuli <anifyuliansyah@gmail.com> - 1.2.4-1
- Settings: an icon in front of every section, to find it at a glance

* Tue Dec 29 2026 Anifyuli <anifyuliansyah@gmail.com> - 1.2.3-1
- Devices, in a narrow window: long ADB console or Logcat output scrolls in the console, not the whole panel

* Tue Dec 29 2026 Anifyuli <anifyuliansyah@gmail.com> - 1.2.2-1
- AppImage and Flatpak: Qt's Wayland EGL client integration is bundled, so the window is no longer black on Wayland

* Tue Dec 29 2026 Anifyuli <anifyuliansyah@gmail.com> - 1.2.1-1
- Flatpak package for FlatPark, made from the AppImage
- In a Flatpak: the app's own window icon, no update notice
- Windows and macOS builds: VERSION is now VERSION.txt

* Sat Dec 26 2026 Anifyuli <anifyuliansyah@gmail.com> - 1.2.0-1
- Nix flake with NixOS, nix-darwin and home-manager modules (thanks to fmway)
- AppStream metadata for GNOME Software, Discover and other software centres
- A missing custom Java Home no longer hides the detected Java

* Fri Dec 25 2026 Anifyuli <anifyuliansyah@gmail.com> - 1.1.3-1
- Refresh buttons spin on every click; buttons react when pressed; pages fade in
- Button colours by urgency: main action filled, destructive actions red, no bare-text buttons
- The Emulators page opens about eight times faster

* Fri Dec 25 2026 Anifyuli <anifyuliansyah@gmail.com> - 1.1.2-1
- Extended controls: a map (OpenStreetMap) to pick the location
- Extended controls from a popped-out device window (More menu)
- Extended controls: the selected section in the accent colour, with tidier spacing

* Fri Dec 25 2026 Anifyuli <anifyuliansyah@gmail.com> - 1.1.1-1
- SDK cleaner (SDK Packages, Clean Up): system images no emulator uses and older Build-Tools, NDK and CMake versions, with the space each takes
- Fixed: opening the Update Sites tab printed a TypeError

* Fri Dec 25 2026 Anifyuli <anifyuliansyah@gmail.com> - 1.0.0-1
- Extended controls for emulators: location (a point or a GPX/KML route), cellular, battery, phone calls and SMS, virtual sensors, fingerprint and snapshots

* Fri Dec 25 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.9.0-1
- Downloads in the background: closing Kryu mid-download keeps it working in the tray, then it quits
- Install, update and remove join a queue instead of waiting; notifications at start, 50%, 90% and done
- Command-line tools download shows real progress and no longer needs unzip
- NixOS: errors now point to programs.nix-ld.enable when the SDK's programs can't start
- Fixed: the emulator start animation kept spinning after a quick boot or when the emulator was closed

* Fri Dec 25 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.8.0-1
- Wi-Fi pairing by QR code, as in Android Studio (Devices > Pair)
- Logcat viewer on the Devices page: live, filtered by level, app and text
- Drag & drop onto a device screen: APKs install, other files go to Download
- An AppImage for other Linux distributions; much smaller Windows packages
- Fixed: a pop-out losing its device left a ReferenceError; the console card was cut off in a narrow window

* Thu Dec 24 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.7.0-1
- Update now refreshes the repositories first on Fedora and openSUSE (dnf --refresh, zypper refresh)
- SDK Packages: a red X marks packages to remove; icons on Remove and Install Selected
- Starter Pack: an installed emulator can be unticked to skip the system image and first emulator
- Scroll bars no longer cover buttons at the right edge

* Thu Dec 24 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.6.1-1
- MCP server for AI agents (by fiandev): kryu mcp over stdio or HTTP, and Settings › MCP Server
- A popped-out device follows a frame change on the Devices page at once
- GUI guide with screenshots; MCP docs, shell completion and translations

* Thu Dec 24 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.6.0-1
- Pop out several devices at once, each in its own window and stream
- Java for SDK tools: Kryu's own JetBrains Runtime (as Android Studio), the system's, or Java Home; kryu java commands
- Latest command-line tools from Google's repository (their sdkmanager needs no Java)
- Settings: Rendering (graphics API) choice; Traditional Chinese (Taiwan)
- ADB console in colour, Script Preview line numbers, editable screenshot folder
- Clear messages when sdkmanager or avdmanager have no Java
- Smoother: the Logs page no longer redraws while idle, no hover flicker
- Windows and macOS: smooth phone mirroring (FFmpeg) and app icons

* Thu Dec 24 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.5.1-1
- Update dialog: what's new, your system, update with the package manager (pkexec) and restart; download progress on Windows and macOS; Later, Skip this version, reminders setting
- What's new for the installed version in Settings, offline
- One Kryu at a time; closing the main window quits Kryu, pop-out included
- Pop-out device window gets its own taskbar entry and Alt+Tab icon
- A booting emulator gets its AVD name without restarting Kryu
- Smoother emulator start/stop ring; button icons no longer stay tilted

* Thu Dec 24 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.5.0-1
- Emulators mirror at 60 fps straight from the emulator (gRPC), with touch, keys and typing; scrcpy as fallback
- Type on the mirrored device with the keyboard
- Edit an emulator with the full Create form; headless and cold boot starts (also kryu avd start --headless)
- A ring around the emulator's icon while it starts or stops
- Rename devices, edit saved connections, Turn Screen Off button; tidier Devices page
- Logs: sources, search, emulator output and app warnings
- Screenshot folder setting
- Keep Awake restores the phone's screen timeout after it disconnects
- Frames: no hairline or corner leaks; outline device keys

* Wed Dec 23 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.4.1-1
- Windows and macOS builds update themselves from GitHub Releases; Linux packages show a notice
- Seven languages (English, Spanish, Portuguese, Chinese, Japanese, Korean, Indonesian), switched live
- mise, declaratively: environment variables and tools in mise's config
- Starter Pack: the emulator is optional; asdf and Watchman install; fvm removed
- SDK package search across both tabs with fuzzy matching; package sizes
- Accent picker with Material 3 colors; tidier Settings; readable button text
- Emulator acceleration check with setup help per OS; Dashboard shows the GPU in use
- Less memory: idle pages are released

* Wed Dec 23 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.4.0-1
- Progress panel for downloads, installs and updates; progress in kryu too
- Confirmation before updating, installing, removing, rebooting and deleting
- Consistent status pills; installed SDK groups stand out
- No QFSFileEngine warnings without an SDK

* Wed Dec 23 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.3.2-1
- Fix the installed app failing to start (Module "Kryu" contains no type named "Main")

* Wed Dec 23 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.3.1-1
- kryu sdk starter: the Starter Pack on the command line

* Wed Dec 23 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.3.0-1
- Starter Pack: guided Android SDK setup for beginners
- Shell completion for kryu (bash, zsh, fish, PowerShell)
- GUI --verbose, --help and --version; kryu -V for the version
- SDK status in the sidebar footer; Material 3 tooltips
- User guides for the app and the command line

* Wed Dec 23 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.2.1-1
- Shown name is now "Kryu: SDK Manager for Android"
- Credit the app icon's sources

* Wed Dec 23 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.2.0-1
- New kryu command-line tool (sdk, avd, devices)
- Pop-out device window gets its own taskbar entry

* Wed Dec 23 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.1.0-1
- First public release: SDK packages, AVD wizard, device mirroring with
  frames, floating device window, environment and tool setup
