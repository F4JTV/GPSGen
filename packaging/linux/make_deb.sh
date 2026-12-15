#!/usr/bin/env bash
# Builds gpsgen_<version>_<arch>.deb for Ubuntu 24.04 (uses the distribution Qt).
#
# Usage: packaging/linux/make_deb.sh            (builds first if needed)
# Install: sudo apt install ./gpsgen_1.0.0_amd64.deb
set -euo pipefail

SRC="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD="$SRC/build"
VERSION="$(sed -n 's/^project(GPSGen VERSION \([0-9.]*\).*/\1/p' "$SRC/CMakeLists.txt")"
ARCH="$(dpkg --print-architecture)"
STAGE="$BUILD/deb/gpsgen_${VERSION}_${ARCH}"

if [ ! -x "$BUILD/gpsgen" ]; then
    "$SRC/packaging/linux/build_linux.sh"
fi

rm -rf "$STAGE"
install -Dm755 "$BUILD/gpsgen" "$STAGE/usr/bin/gpsgen"
install -Dm644 "$SRC/packaging/linux/gpsgen.desktop" "$STAGE/usr/share/applications/gpsgen.desktop"
install -Dm644 "$SRC/resources/icons/gpsgen.svg" "$STAGE/usr/share/icons/hicolor/scalable/apps/gpsgen.svg"
for s in 32 48 64 128 256 512; do
    install -Dm644 "$SRC/resources/icons/gpsgen-$s.png" "$STAGE/usr/share/icons/hicolor/${s}x${s}/apps/gpsgen.png"
done
install -Dm644 "$SRC/README.md" "$STAGE/usr/share/doc/gpsgen/README.md"
install -Dm644 "$SRC/THIRD_PARTY_NOTICES.md" "$STAGE/usr/share/doc/gpsgen/THIRD_PARTY_NOTICES.md"
install -Dm644 "$SRC/LICENSE" "$STAGE/usr/share/doc/gpsgen/copyright"
strip --strip-unneeded "$STAGE/usr/bin/gpsgen"

# Shared library dependencies of the binary
TMP="$(mktemp -d)"
mkdir -p "$TMP/debian"
printf 'Source: gpsgen\n\nPackage: gpsgen\nArchitecture: any\n' > "$TMP/debian/control"
SHLIBS="$(cd "$TMP" && dpkg-shlibdeps -O "$STAGE/usr/bin/gpsgen" 2>/dev/null | sed -n 's/^shlibs:Depends=//p')"
rm -rf "$TMP"

# QML modules are loaded at run time: list them explicitly.
QML_DEPS="qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, \
qml6-module-qtquick-shapes, qml6-module-qtquick-templates, qml6-module-qtquick-window, \
qml6-module-qtqml-workerscript, qml6-module-qtqml-models, qt6-qpa-plugins"

INSTALLED_SIZE="$(du -sk "$STAGE/usr" | cut -f1)"
mkdir -p "$STAGE/DEBIAN"
cat > "$STAGE/DEBIAN/control" <<EOF
Package: gpsgen
Version: $VERSION
Section: hamradio
Priority: optional
Architecture: $ARCH
Installed-Size: $INSTALLED_SIZE
Depends: ${SHLIBS:+$SHLIBS, }$QML_DEPS, libhackrf0
Maintainer: GPSGen contributors <noreply@localhost>
Description: GPS L1 C/A signal simulator for HackRF
 Generates GPS signals in real time for a fixed position or a route drawn
 on a map, with live control of the position, the satellites and the level,
 for wired (coaxial) tests of GPS receivers. Ephemerides are downloaded
 automatically from the IGS (BKG data centre).
EOF

dpkg-deb --root-owner-group --build "$STAGE" "$SRC/gpsgen_${VERSION}_${ARCH}.deb"
echo
echo "Package: $SRC/gpsgen_${VERSION}_${ARCH}.deb"
echo "Install: sudo apt install ./gpsgen_${VERSION}_${ARCH}.deb"
