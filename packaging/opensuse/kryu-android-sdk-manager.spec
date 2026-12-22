#
# spec file for package kryu-android-sdk-manager (openSUSE / OBS)
#
# Copyright (c) 2026 Anifyuli and the Kryu contributors
# Released under the MIT License.
#

Name:           kryu-android-sdk-manager
Version:        0.1.0
Release:        0
Summary:        Android SDK, emulator and device manager without Android Studio
License:        MIT AND Apache-2.0
Group:          Development/Tools/Other
URL:            https://github.com/Anifyuli/kryu-android-sdk-manager
Source0:        %{name}-%{version}.tar.gz
BuildRequires:  cmake
BuildRequires:  gcc-c++
BuildRequires:  desktop-file-utils
BuildRequires:  hicolor-icon-theme
BuildRequires:  cmake(Qt6Core)
BuildRequires:  cmake(Qt6Gui)
BuildRequires:  cmake(Qt6Widgets)
BuildRequires:  cmake(Qt6Network)
BuildRequires:  cmake(Qt6Qml)
BuildRequires:  cmake(Qt6Quick)
BuildRequires:  cmake(Qt6QuickControls2)
BuildRequires:  cmake(Qt6Svg)
BuildRequires:  cmake(Qt6LinguistTools)
BuildRequires:  pkgconfig(libavcodec)
BuildRequires:  pkgconfig(libavutil)
BuildRequires:  pkgconfig(libswscale)
# QML modules and the SVG image plugin are loaded at runtime.
Requires:       qt6-declarative-imports
Requires:       qt6-svg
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
%autosetup -p1

%build
%cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_SKIP_INSTALL_RPATH=ON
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
