#!/usr/bin/env bash
# Builds GPSGen on Linux (Ubuntu 24.04: Qt 6.4 from the distribution).
#
# Build dependencies (Ubuntu 24.04):
#   sudo apt install build-essential cmake ninja-build qt6-base-dev \
#        qt6-declarative-dev qml6-module-qtquick qml6-module-qtquick-controls \
#        qml6-module-qtquick-layouts qml6-module-qtquick-shapes \
#        qml6-module-qtquick-window qml6-module-qtquick-templates \
#        qml6-module-qtqml-workerscript libhackrf0
#
# Usage: packaging/linux/build_linux.sh [--test]
#   --test  also runs the core tests (motion model; RINEX/simulator tools
#           are built for manual checks)
set -euo pipefail

SRC="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD="$SRC/build"

cmake -S "$SRC" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD"

if [ "${1:-}" = "--test" ]; then
    "$BUILD/motion_test"
fi

echo
echo "Built: $BUILD/gpsgen"
echo "Run:   $BUILD/gpsgen"
