cmake_minimum_required(VERSION 3.21)

# The version lives in VERSION.txt (not VERSION: on macOS and Windows that
# name would shadow the C++ <version> header; also read by package.nix)
file(READ "${CMAKE_CURRENT_LIST_DIR}/VERSION.txt" KRYU_VERSION)
string(STRIP "${KRYU_VERSION}" KRYU_VERSION)

project(kryu-android-sdk-manager
    VERSION ${KRYU_VERSION}
    DESCRIPTION "Android SDK & emulator manager without Android Studio"
    LANGUAGES CXX
)

# Re-run cmake when the version changes, not only on a fresh configure.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/VERSION.txt")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Link GL as libGL.so.1, which Qt's own libraries need anyway, not GLVND's
# libOpenGL.so.0: that one is missing on a plain Ubuntu, where the AppImage
# then won't start.
set(OpenGL_GL_PREFERENCE LEGACY)
find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    Widgets
    QuickControls2
    Network
    Svg
)

qt_standard_project_setup()

# Qt 6.8's FindWrapOpenGL still links the AGL framework, which the macOS 26
# SDK (Xcode 26) no longer ships: drop it, nothing in Qt Quick uses it.
if(APPLE AND TARGET WrapOpenGL::WrapOpenGL)
    get_target_property(_kryu_gl WrapOpenGL::WrapOpenGL INTERFACE_LINK_LIBRARIES)
    if(_kryu_gl)
        list(FILTER _kryu_gl EXCLUDE REGEX "AGL")
        set_target_properties(WrapOpenGL::WrapOpenGL PROPERTIES INTERFACE_LINK_LIBRARIES "${_kryu_gl}")
    endif()
endif()

# Backends shared by the app and the `kryu` command-line tool.
add_library(kryu-backend STATIC
    src/backend/commandrunner.h
    src/backend/commandrunner.cpp
    src/backend/appsettings.h
    src/backend/appsettings.cpp
    src/backend/logmodel.h
    src/backend/logmodel.cpp
    src/backend/sdkmanager.h
    src/backend/sdkmanager.cpp
    src/backend/avdmanager.h
    src/backend/avdmanager.cpp
    src/backend/envmanager.h
    src/backend/envmanager.cpp
    src/backend/tooldetector.h
    src/backend/tooldetector.cpp
    src/backend/systeminfo.h
    src/backend/systeminfo.cpp
    src/backend/adbmanager.h
    src/backend/adbmanager.cpp
    src/backend/emulatorgrpc.h
    src/backend/emulatorgrpc.cpp
    src/backend/javaruntime.h
    src/backend/javaruntime.cpp
    src/backend/mcpserver.h
    src/backend/mcpserver.cpp
    src/backend/qrpairing.h
    src/backend/logcatmodel.h
    src/backend/logcatmodel.cpp
    src/backend/qrpairing.cpp
    src/thirdparty/qrcodegen/qrcodegen.hpp
    src/thirdparty/qrcodegen/qrcodegen.cpp
)
target_include_directories(kryu-backend PUBLIC src)

# Self-checks, not built by default: cmake --build build --target kryu-checks && ctest --test-dir build
enable_testing()
add_executable(kryu-checks EXCLUDE_FROM_ALL tests/checks.cpp)
target_link_libraries(kryu-checks PRIVATE kryu-backend)
add_test(NAME kryu-checks COMMAND kryu-checks)
target_compile_definitions(kryu-backend PUBLIC KRYU_VERSION="${PROJECT_VERSION}")
# Declarative Nix build (NixOS / nix-darwin / home-manager module): tools and
# shell environment belong to the Nix configuration, so Kryu compiles without
# its imperative installers (no `nix profile install`, no shell-profile writes).
option(KRYU_NIX_MANAGED "Tools/environment managed by Nix (see packaging/nix)" OFF)
if(KRYU_NIX_MANAGED)
    target_compile_definitions(kryu-backend PUBLIC KRYU_NIX_MANAGED)
endif()
target_link_libraries(kryu-backend PUBLIC
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network)

qt_add_executable(kryu-android-sdk-manager
    src/main.cpp
    src/updater.h
    src/updater.cpp
    src/tray.h
    src/tray.cpp
    resources.qrc
)
# Update check against GitHub Releases, on in release builds and distro
# packages only: Windows/macOS install the update, Linux shows a notice.
option(KRYU_SELF_UPDATE "Check GitHub Releases for updates; install them on Windows/macOS" OFF)
if(KRYU_SELF_UPDATE)
    target_compile_definitions(kryu-android-sdk-manager PRIVATE KRYU_SELF_UPDATE)
endif()

# Command-line interface: plain console program, no bundle or GUI subsystem.
add_executable(kryu src/cli/main.cpp)
target_link_libraries(kryu PRIVATE kryu-backend)
# Windows: the icon inside the .exe files, which Explorer, Start menu search
# and shortcuts show (the running window sets its own).
if(WIN32)
    target_sources(kryu-android-sdk-manager PRIVATE resources/windows/kryu.rc)
    target_sources(kryu PRIVATE resources/windows/kryu.rc)
endif()
if(APPLE)
    # Case-insensitive file system: "kryu" would clash with the Kryu/ QML
    # module directory in the build tree.
    set_target_properties(kryu PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/cli)
endif()

# Single QML module "Kryu" with components/ and pages/ subdirectories.
# NEW: Qt generates a qmldir per subdirectory, so files there see the
# module's types.
qt_policy(SET QTP0004 NEW)
set_source_files_properties(qml/Theme.qml qml/AppState.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(kryu-android-sdk-manager
    URI Kryu
    VERSION 1.0
    RESOURCE_PREFIX /
    QML_FILES
        qml/Main.qml
        qml/AppState.qml
        qml/Theme.qml
        qml/components/MButton.qml
        qml/components/RingSpinner.qml
        qml/components/UpdateDialog.qml
        qml/components/ChangelogDialog.qml
        qml/components/DeviceWindow.qml
        qml/components/EmulatorControls.qml
        qml/components/SdkCleaner.qml
        qml/components/OsmMap.qml
        qml/components/MDialogButtons.qml
        qml/components/MCard.qml
        qml/components/MTextField.qml
        qml/components/MListItem.qml
        qml/components/MDivider.qml
        qml/components/MChip.qml
        qml/components/MCheckbox.qml
        qml/components/MSegmented.qml
        qml/components/MComboBox.qml
        qml/components/MToolTip.qml
        qml/components/MConfirmDialog.qml
        qml/components/TaskPanel.qml
        qml/components/AccelHelp.qml
        qml/components/MFileDialog.qml
        qml/components/MFolderDialog.qml
        qml/components/KryuFileChooser.qml
        qml/components/FramedScreen.qml
        qml/pages/DashboardPage.qml
        qml/pages/SdkPackagesPage.qml
        qml/pages/AvdPage.qml
        qml/pages/AvdWizard.qml
        qml/pages/DevicesPage.qml
        qml/pages/EnvironmentPage.qml
        qml/pages/ToolsPage.qml
        qml/pages/LogsPage.qml
        qml/pages/SettingsPage.qml
        qml/pages/StarterPack.qml
)

# Translations — .qm files land in the qrc under :/i18n and are picked up
# by the QTranslator installed in main.cpp based on the system locale.
find_package(Qt6 COMPONENTS LinguistTools QUIET)
if(TARGET Qt6::lrelease)
    qt_add_translations(kryu-android-sdk-manager
        TS_FILES i18n/kryu_id.ts i18n/kryu_es.ts i18n/kryu_pt.ts i18n/kryu_zh_CN.ts i18n/kryu_zh_TW.ts i18n/kryu_ja.ts i18n/kryu_ko.ts
    )
else()
    # Fallback for minimal Qt installs without LinguistTools: compile .qm
    # files with a standalone lrelease binary if one is available.
    find_program(LRELEASE_EXECUTABLE NAMES lrelease lrelease-qt6 lrelease-pro)
    if(LRELEASE_EXECUTABLE)
        set(KRYU_QM_DIR ${CMAKE_CURRENT_BINARY_DIR}/i18n)
        file(GLOB KRYU_TS_FILES CONFIGURE_DEPENDS i18n/*.ts)
        set(KRYU_QM_FILES "")
        foreach(ts_file ${KRYU_TS_FILES})
            get_filename_component(qm_name ${ts_file} NAME_WE)
            set(qm_file ${KRYU_QM_DIR}/${qm_name}.qm)
            add_custom_command(
                OUTPUT ${qm_file}
                COMMAND ${CMAKE_COMMAND} -E make_directory ${KRYU_QM_DIR}
                COMMAND ${LRELEASE_EXECUTABLE} ${ts_file} -qm ${qm_file}
                DEPENDS ${ts_file}
                COMMENT "Generating ${qm_name}.qm"
            )
            list(APPEND KRYU_QM_FILES ${qm_file})
            set_source_files_properties(${qm_file}
                PROPERTIES QT_RESOURCE_ALIAS ${qm_name}.qm)
        endforeach()
        qt_add_resources(kryu-android-sdk-manager "kryu_translations"
            PREFIX "/i18n"
            FILES ${KRYU_QM_FILES}
        )
    endif()
endif()

target_link_libraries(kryu-android-sdk-manager PRIVATE
    kryu-backend
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::Widgets
    Qt6::QuickControls2
    Qt6::Network
    Qt6::Svg
)

include(GNUInstallDirs)
install(TARGETS kryu-android-sdk-manager kryu
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
# Launcher icon: raster artwork installed at every hicolor size.
foreach(size 16 22 24 32 48 64 128 256 512)
    install(FILES resources/icons/png/kryu-${size}.png
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps
        RENAME kryu-android-sdk-manager.png
    )
endforeach()
install(FILES resources/desktop/kryu-android-sdk-manager.desktop
    resources/desktop/kryu-android-sdk-manager-device.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
# The pop-out device window's own taskbar/task-switcher icon (its app id
# matches kryu-android-sdk-manager-device.desktop).
install(FILES resources/icons/device-window.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    RENAME kryu-android-sdk-manager-device.svg
)
# Shell completions for `kryu` (PowerShell's ships in the Windows zip/msi),
# and the AppStream metadata software centres show.
if(UNIX AND NOT APPLE)
    install(FILES resources/desktop/io.github.anifyuli.kryu_android_sdk_manager.metainfo.xml
        DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
    install(FILES completions/kryu.bash
        DESTINATION ${CMAKE_INSTALL_DATADIR}/bash-completion/completions RENAME kryu)
    install(FILES completions/_kryu
        DESTINATION ${CMAKE_INSTALL_DATADIR}/zsh/site-functions)
    install(FILES completions/kryu.fish
        DESTINATION ${CMAKE_INSTALL_DATADIR}/fish/vendor_completions.d)
endif()

# ---------------------------------------------------------------------------
# CPack — used by CI to produce the Debian package.
# RPMs are built via Fedora Copr using kryu-android-sdk-manager.spec.
# ---------------------------------------------------------------------------
set(CPACK_PACKAGE_NAME "kryu-android-sdk-manager")
set(CPACK_PACKAGE_VENDOR "Kryu")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY
    "Android SDK and emulator manager without Android Studio")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/anifyuli/kryu-android-sdk-manager")
set(CPACK_PACKAGE_CONTACT "Kryu")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "kryu-android-sdk-manager")

set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Kryu")
set(CPACK_DEBIAN_PACKAGE_SECTION "devel")
set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_GENERATE_SHLIBS ON)

set(CPACK_GENERATOR "DEB")
include(CPack)

# Optional: smooth device screen streaming (H.264 via libavcodec).
# Without it the Devices page falls back to screenshots.
# FFMPEG_ROOT: an FFmpeg with include/ and lib/ (the Windows and macOS
# release builds, which have no pkg-config); otherwise pkg-config.
set(FFMPEG_ROOT "" CACHE PATH "FFmpeg folder with include/ and lib/ (instead of pkg-config)")
if(FFMPEG_ROOT)
    find_path(FFMPEG_INCLUDE_DIR libavcodec/avcodec.h PATHS "${FFMPEG_ROOT}/include" NO_DEFAULT_PATH)
    set(FFMPEG_LIBS "")
    foreach(lib avcodec avutil swscale)
        find_library(FFMPEG_${lib}_LIBRARY NAMES ${lib} PATHS "${FFMPEG_ROOT}/lib" NO_DEFAULT_PATH)
        if(FFMPEG_${lib}_LIBRARY)
            list(APPEND FFMPEG_LIBS "${FFMPEG_${lib}_LIBRARY}")
        endif()
    endforeach()
    list(LENGTH FFMPEG_LIBS FFMPEG_LIB_COUNT)
    if(FFMPEG_INCLUDE_DIR AND FFMPEG_LIB_COUNT EQUAL 3)
        target_include_directories(kryu-backend PUBLIC "${FFMPEG_INCLUDE_DIR}")
        target_link_libraries(kryu-backend PUBLIC ${FFMPEG_LIBS})
        set(LIBAVCODEC_FOUND TRUE)
    else()
        message(WARNING "FFMPEG_ROOT=${FFMPEG_ROOT} has no avcodec/avutil/swscale")
    endif()
else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(LIBAVCODEC IMPORTED_TARGET libavcodec libavutil libswscale)
    endif()
    if(LIBAVCODEC_FOUND)
        target_link_libraries(kryu-backend PUBLIC PkgConfig::LIBAVCODEC)
    endif()
endif()
if(LIBAVCODEC_FOUND)
    target_compile_definitions(kryu-backend PRIVATE KRYU_HAVE_FFMPEG)
    message(STATUS "libavcodec found: device screens stream as H.264")
else()
    message(STATUS "libavcodec not found: device screen streaming uses screenshots")
endif()
