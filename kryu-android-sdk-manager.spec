Name:           kryu-android-sdk-manager
Version:        0.2.1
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
%cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_SKIP_INSTALL_RPATH=ON
%cmake_build

%install
%cmake_install

%check
desktop-file-validate %{buildroot}%{_datadir}/applications/%{name}.desktop

%files
%license LICENSE LICENSES/Apache-2.0.txt THIRD-PARTY-NOTICES.md
%doc README.md CHANGELOG.md
%{_bindir}/%{name}
%{_bindir}/kryu
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png

%changelog
* Wed Dec 23 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.2.1-1
- Shown name is now "Kryu: SDK Manager for Android"
- Credit the app icon's sources

* Wed Dec 23 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.2.0-1
- New kryu command-line tool (sdk, avd, devices)
- Pop-out device window gets its own taskbar entry

* Wed Dec 23 2026 Anifyuli <anifyuliansyah@gmail.com> - 0.1.0-1
- First public release: SDK packages, AVD wizard, device mirroring with
  frames, floating device window, environment and tool setup
