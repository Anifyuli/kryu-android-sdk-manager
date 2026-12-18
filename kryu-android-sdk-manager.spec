Name:           kryu-android-sdk-manager
Version:        0.1.0
Release:        1%{?dist}
Summary:        Android SDK and emulator manager without Android Studio

License:        MIT
URL:            https://github.com/anifyuli/kryu-android-sdk-manager
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake
BuildRequires:  gcc-c++
BuildRequires:  make
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  qt6-qtsvg-devel

Requires:       qt6-qtbase
Requires:       qt6-qtdeclarative
Requires:       qt6-qtsvg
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
%cmake --build %_target_builddir --parallel %{?_smp_mflags}

%install
%cmake --install %_target_builddir

%files
%{_bindir}/kryu-android-sdk-manager
%{_datadir}/applications/kryu-android-sdk-manager.desktop
%{_datadir}/icons/hicolor/scalable/apps/kryu-android-sdk-manager.svg

%changelog
* Fri Dec 18 2026 Kryu <kryu@localhost> - 0.1.0-1
- Initial release
