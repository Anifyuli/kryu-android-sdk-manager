#!/bin/bash
# Builds Kryu as an AppImage: Qt and a minimal FFmpeg (H.264 decoder only)
# inside, so it runs on Linux distributions without a Kryu package.
#
#   QT_ROOT_DIR=/path/to/Qt/6.8.3/gcc_64 packaging/appimage/build-appimage.sh [version]
#
# Build it on an old distribution (the release uses Ubuntu 22.04): the
# AppImage needs a glibc at least as new as the one it was built with.
# Needs cmake, ninja, a C/C++ compiler, nasm, curl and the X11/GL headers Qt
# needs. Writes dist/kryu-android-sdk-manager-<version>-<arch>.AppImage.
set -euo pipefail

: "${QT_ROOT_DIR:?set QT_ROOT_DIR to the Qt installation (…/6.8.3/gcc_64)}"
SRC=$(cd "$(dirname "$0")/../.." && pwd)
VERSION=${1:-$(tr -d '[:space:]' < "$SRC/VERSION.txt")}
ARCH=$(uname -m)
WORK=${WORK:-$SRC/build-appimage}
FFMPEG_VERSION=8.1.4
mkdir -p "$WORK" "$SRC/dist"
cd "$WORK"

# FFmpeg: only what Kryu uses (avcodec's H.264 decoder, avutil, swscale).
FF="$WORK/ffmpeg"
if [ ! -f "$FF/lib/libavcodec.so" ]; then
    curl -sSLf --retry 5 --retry-all-errors -o ffmpeg.tar.xz "https://ffmpeg.org/releases/ffmpeg-$FFMPEG_VERSION.tar.xz"
    tar xf ffmpeg.tar.xz
    mkdir -p ffbuild && cd ffbuild
    "../ffmpeg-$FFMPEG_VERSION/configure" --prefix="$FF" \
        --disable-everything --enable-decoder=h264 \
        --disable-programs --disable-doc --disable-avdevice --disable-avformat \
        --disable-avfilter --disable-swresample --disable-network --disable-autodetect \
        --enable-shared --disable-static
    make -j"$(nproc)"
    make install
    cd ..
fi

cmake -S "$SRC" -B kryu -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_PREFIX_PATH="$QT_ROOT_DIR" \
    -DKRYU_SELF_UPDATE=ON \
    -DFFMPEG_ROOT="$FF"
cmake --build kryu
rm -rf AppDir
DESTDIR="$WORK/AppDir" cmake --install kryu
# The pop-out's own launcher entry only means something when installed.
rm -f AppDir/usr/share/applications/kryu-android-sdk-manager-device.desktop
install -Dm644 "ffmpeg-$FFMPEG_VERSION/COPYING.LGPLv2.1" AppDir/usr/share/licenses/FFmpeg-LICENSE.txt
install -Dm644 "$SRC/LICENSE" "$SRC/THIRD-PARTY-NOTICES.md" -t AppDir/usr/share/licenses/kryu-android-sdk-manager

for tool in linuxdeploy linuxdeploy-plugin-qt; do
    [ -x "$tool-$ARCH.AppImage" ] || {
        curl -sSLf --retry 5 --retry-all-errors -o "$tool-$ARCH.AppImage" \
            "https://github.com/linuxdeploy/$tool/releases/download/continuous/$tool-$ARCH.AppImage"
        chmod +x "$tool-$ARCH.AppImage"
    }
done

# The Kryu QML module is compiled into the binary; its build folder only
# answers the import scanner. Wayland comes along for Wayland desktops.
export APPIMAGE_EXTRACT_AND_RUN=1
export QMAKE="$QT_ROOT_DIR/bin/qmake"
export QML_SOURCES_PATHS="$SRC/qml"
export QML_MODULES_PATHS="$WORK/kryu"
export EXTRA_QT_MODULES="svg;waylandclient"
# (libqwayland-generic/-egl up to Qt 6.9, one libqwayland after that.)
EXTRA_PLATFORM_PLUGINS=$(cd "$QT_ROOT_DIR/plugins/platforms" && ls libqwayland*.so | paste -sd';')
export EXTRA_PLATFORM_PLUGINS
export LD_LIBRARY_PATH="$FF/lib:$QT_ROOT_DIR/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
# The Qt plugin doesn't bring Wayland's EGL client integration: without it Qt
# Quick gets no OpenGL on Wayland and the window stays black.
GFX=AppDir/usr/plugins/wayland-graphics-integration-client
mkdir -p "$GFX"
cp "$QT_ROOT_DIR"/plugins/wayland-graphics-integration-client/*.so "$GFX/"
export LDAI_OUTPUT="$SRC/dist/kryu-android-sdk-manager-$VERSION-$ARCH.AppImage"
"./linuxdeploy-$ARCH.AppImage" --appdir AppDir \
    -e AppDir/usr/bin/kryu-android-sdk-manager -e AppDir/usr/bin/kryu \
    --deploy-deps-only "$GFX" \
    -d AppDir/usr/share/applications/kryu-android-sdk-manager.desktop \
    -i AppDir/usr/share/icons/hicolor/256x256/apps/kryu-android-sdk-manager.png \
    --plugin qt --output appimage
ls -l "$LDAI_OUTPUT"
