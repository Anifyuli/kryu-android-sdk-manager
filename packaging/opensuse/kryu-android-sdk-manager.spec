# openSUSE / OBS spec for Kryu Android SDK Manager.
# OBS: add this file plus the upstream tarball as sources, or use
# `osc` with a project checkout — see packaging/README.md.
#
# Local test build (openSUSE/Tumbleweed):
#   rpmbuild -ba kryu-android-sdk-manager.spec
Name:           kryu-android-sdk-manager
Version:        0.1.0
Release:        0%{?dist}
Summary:        Android SDK and emulator manager without Android Studio

License:        MIT
URL:            https://github.com/anifyuli/kryu-android-sdk-manager
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake
BuildRequires:  gcc-c++
BuildRequires:  libqt6core-devel
BuildRequires:  libqt6gui-devel
BuildRequires:  libqt6qml-devel
BuildRequires:  libqt6quick-devel
BuildRequires:  libqt6quickcontrols2-devel
BuildRequires:  libqt6network-devel
BuildRequires:  libqt6svg-devel
BuildRequires:  libqt6linguist-devel

Requires:       libqt6core6
Requires:       libqt6gui6
Requires:       libqt6qml6
Requires:       libqt6quick6
Requires:       libqt6quickcontrols2-6
Requires:       libqt6network6
Requires:       libqt6svg6
Requires:       hicolor-icon-theme
Requires:       unzip

%description
Kryu is a Qt 6 + QML desktop application that helps install and manage the
Android SDK, system images and emulators (AVD) without requiring Android
Studio, and configures ANDROID_HOME / JAVA_HOME / PATH for shells so that
Kotlin, Java, Flutter and React Native projects can build right away.

%prep
%autosetup -n %{name}-%{version}

%build
%cmake -B %_target_builddir \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=%{_prefix}
%cmake_build %_target_builddir

%install
%cmake_install %_target_builddir

%files
%{_bindir}/kryu-android-sdk-manager
%{_datadir}/applications/kryu-android-sdk-manager.desktop
%{_datadir}/icons/hicolor/*/apps/kryu-android-sdk-manager.png
%license LICENSE

%changelog
* Sun Dec 22 2026 Anifyuli <anifyuli@users.noreply.github.com> - 0.1.0-0
- Initial release
