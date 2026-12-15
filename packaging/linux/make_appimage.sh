#!/usr/bin/env bash
# Builds GPSGen-<version>-<arch>.AppImage with linuxdeploy and its Qt plugin.
#
# The AppImage bundles Qt and libhackrf/libusb from the build machine, so it
# runs on distributions with a glibc at least as recent as the build machine's
# (Ubuntu 24.04: glibc 2.39). For older systems, build on an older distribution.
#
# Usage: packaging/linux/make_appimage.sh
#   QMAKE=/path/to/qmake6 selects another Qt (default: qmake6 or /usr/lib/qt6/bin/qmake)
#
# Note: the HackRF still needs a udev rule on the target system for a normal
# user (package hackrf or libhackrf0, or 53-hackrf.rules from the HackRF repo).
set -euo pipefail

SRC="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD="$SRC/build"
WORK="$BUILD/appimage"
ARCH="$(uname -m)"
VERSION="$(sed -n 's/^project(GPSGen VERSION \([0-9.]*\).*/\1/p' "$SRC/CMakeLists.txt")"
TOOLS="$WORK/tools"
APPDIR="$WORK/AppDir"

if [ -z "${QMAKE:-}" ]; then
    QMAKE="$(command -v qmake6 || true)"
    [ -z "$QMAKE" ] && [ -x /usr/lib/qt6/bin/qmake ] && QMAKE=/usr/lib/qt6/bin/qmake
fi
[ -n "${QMAKE:-}" ] || { echo "qmake for Qt 6 not found: set QMAKE"; exit 1; }
export QMAKE

if [ ! -x "$BUILD/gpsgen" ]; then
    "$SRC/packaging/linux/build_linux.sh"
fi

mkdir -p "$TOOLS"
fetch() { # url file
    [ -x "$TOOLS/$2" ] || { curl -fL -o "$TOOLS/$2" "$1"; chmod +x "$TOOLS/$2"; }
}
fetch "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-$ARCH.AppImage" linuxdeploy
fetch "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-$ARCH.AppImage" linuxdeploy-plugin-qt

rm -rf "$APPDIR"
install -Dm755 "$BUILD/gpsgen" "$APPDIR/usr/bin/gpsgen"
install -Dm644 "$SRC/packaging/linux/gpsgen.desktop" "$APPDIR/usr/share/applications/gpsgen.desktop"
install -Dm644 "$SRC/resources/icons/gpsgen-256.png" "$APPDIR/usr/share/icons/hicolor/256x256/apps/gpsgen.png"

# libhackrf is loaded with dlopen: copy it (and libusb) next to the binary,
# where GPSGen looks first.
HACKRF_LIB="$(ldconfig -p | awk '/libhackrf\.so\.0 /{print $NF; exit}')"
if [ -n "$HACKRF_LIB" ]; then
    cp -L "$HACKRF_LIB" "$APPDIR/usr/bin/libhackrf.so.0"
    USB_LIB="$(ldd "$HACKRF_LIB" | awk '/libusb-1.0/{print $3; exit}')"
    [ -n "$USB_LIB" ] && cp -L "$USB_LIB" "$APPDIR/usr/bin/"
else
    echo "WARNING: libhackrf.so.0 not found on this system; the AppImage will use the target's libhackrf"
fi

# Qt libraries used by Qt for their own reasons are found through qmake.
export LD_LIBRARY_PATH="$("$QMAKE" -query QT_INSTALL_LIBS)${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QML_SOURCES_PATHS="$SRC/qml"
export EXTRA_QT_MODULES="network;quickcontrols2"
# Wayland platform plugin when installed (package qt6-wayland)
if [ -e "$("$QMAKE" -query QT_INSTALL_PLUGINS)/platforms/libqwayland-generic.so" ]; then
    export EXTRA_PLATFORM_PLUGINS="libqwayland-generic.so"
fi
export APPIMAGE_EXTRACT_AND_RUN=1
export LDAI_OUTPUT="$SRC/GPSGen-$VERSION-$ARCH.AppImage"
export OUTPUT="$LDAI_OUTPUT"

cd "$WORK"
"$TOOLS/linuxdeploy" --appdir "$APPDIR" \
    --desktop-file "$APPDIR/usr/share/applications/gpsgen.desktop" \
    --icon-file "$APPDIR/usr/share/icons/hicolor/256x256/apps/gpsgen.png" \
    --library "$APPDIR/usr/bin/libhackrf.so.0" \
    --plugin qt --output appimage

echo
echo "AppImage: $LDAI_OUTPUT"
