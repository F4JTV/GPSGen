#!/usr/bin/env bash
# Builds the GPSGen APK for Android (arm64-v8a by default).
#
# Requirements (Linux host):
#   - Qt 6.8+ for Android and the matching desktop Qt (Qt online installer)
#   - Android SDK (platform 34, build-tools) and NDK r26 or newer
#   - JDK 17, git, cmake, ninja, python3
#
# Environment (adapt to your installation):
#   QT_ANDROID        e.g. ~/Qt/6.8.3/android_arm64_v8a
#   QT_HOST           e.g. ~/Qt/6.8.3/gcc_64
#   ANDROID_SDK_ROOT  e.g. ~/Android/Sdk
#   ANDROID_NDK_ROOT  e.g. ~/Android/Sdk/ndk/26.1.10909125
#   ABI               arm64-v8a (default) or armeabi-v7a, x86_64
#
# The script fetches and builds libusb and libhackrf (patched with
# hackrf_open_by_fd, see patch_libhackrf.py) and KDAB's OpenSSL build
# (HTTPS for ephemerides and map tiles), then builds the APK.
#
# Result: build-android-<abi>/android-build/build/outputs/apk/...
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SRC="$(cd "$HERE/../.." && pwd)"
ABI="${ABI:-arm64-v8a}"
API=24
LIBUSB_TAG=v1.0.27
HACKRF_TAG=v2024.02.1

: "${QT_ANDROID:?set QT_ANDROID to the Qt for Android directory (…/android_arm64_v8a)}"
: "${QT_HOST:?set QT_HOST to the desktop Qt directory (…/gcc_64)}"
: "${ANDROID_SDK_ROOT:?set ANDROID_SDK_ROOT}"
: "${ANDROID_NDK_ROOT:?set ANDROID_NDK_ROOT}"

BUILD="$SRC/build-android-$ABI"
DEPS="$BUILD/deps"
LIBS="$BUILD/libs"
mkdir -p "$DEPS" "$LIBS"

log() { printf '\n==> %s\n' "$*"; }

fetch() { # url tag dir
    if [ ! -d "$3/.git" ]; then
        git clone --depth 1 --branch "$2" "$1" "$3"
    fi
}

log "Fetching sources"
fetch https://github.com/libusb/libusb.git "$LIBUSB_TAG" "$DEPS/libusb"
fetch https://github.com/greatscottgadgets/hackrf.git "$HACKRF_TAG" "$DEPS/hackrf"
if [ ! -d "$DEPS/android_openssl/.git" ]; then
    git clone --depth 1 https://github.com/KDAB/android_openssl.git "$DEPS/android_openssl"
fi

log "Building libusb ($ABI)"
"$ANDROID_NDK_ROOT/ndk-build" -C "$DEPS/libusb/android/jni" \
    APP_ABI="$ABI" APP_PLATFORM="android-$API" -j"$(nproc)"
cp "$DEPS/libusb/android/libs/$ABI/libusb1.0.so" "$LIBS/"

log "Patching and building libhackrf ($ABI)"
python3 "$HERE/patch_libhackrf.py" "$DEPS/hackrf"
cmake -S "$DEPS/hackrf/host/libhackrf" -B "$BUILD/libhackrf" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_ROOT/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="$ABI" -DANDROID_PLATFORM="android-$API" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PLATFORM_NO_VERSIONED_SONAME=ON \
    -DTHREADS_PTHREAD_ARG=2 \
    -DLIBUSB_INCLUDE_DIR="$DEPS/libusb/libusb" \
    -DLIBUSB_LIBRARIES="$LIBS/libusb1.0.so"
cmake --build "$BUILD/libhackrf" --target hackrf
cp -L "$BUILD/libhackrf/src/libhackrf.so" "$LIBS/libhackrf.so"

log "Configuring GPSGen"
"$QT_ANDROID/bin/qt-cmake" -S "$SRC" -B "$BUILD/app" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DQT_HOST_PATH="$QT_HOST" \
    -DANDROID_SDK_ROOT="$ANDROID_SDK_ROOT" \
    -DANDROID_NDK_ROOT="$ANDROID_NDK_ROOT" \
    -DGPSGEN_ANDROID_LIBS_DIR="$LIBS" \
    -DGPSGEN_ANDROID_OPENSSL="$DEPS/android_openssl" \
    -DGPSGEN_BUILD_TESTS=OFF

log "Building the APK"
cmake --build "$BUILD/app" --target apk

APK="$BUILD/app/android-build/gpsgen.apk"
if [ ! -f "$APK" ]; then
    APK="$(find "$BUILD/app" -name '*.apk' ! -name '*-signed.apk' ! -name '*-aligned.apk' 2>/dev/null | head -n 1)"
fi
if [ -z "$APK" ] || [ ! -f "$APK" ]; then
    log "APK not found (see the build output)"
    exit 1
fi

# androiddeployqt produces an unsigned APK; Android refuses to install it
# ("INSTALL_PARSE_FAILED_NO_CERTIFICATES"). Sign it with the Android debug
# key so it installs for testing. For a store release, sign with your own key.
log "Signing the APK with the debug key"
BT="$(ls -d "$ANDROID_SDK_ROOT"/build-tools/* 2>/dev/null | sort -V | tail -n 1)"
KEYSTORE="$HOME/.android/debug.keystore"
if [ -z "$BT" ] || [ ! -x "$BT/apksigner" ]; then
    log "apksigner not found in the SDK build-tools: leaving the APK unsigned"
    log "APK (unsigned): $APK"
    exit 0
fi
if [ ! -f "$KEYSTORE" ]; then
    mkdir -p "$HOME/.android"
    keytool -genkeypair -dname "CN=Android Debug,O=Android,C=US" -keystore "$KEYSTORE" \
        -storepass android -keypass android -alias androiddebugkey \
        -keyalg RSA -keysize 2048 -validity 10000
fi
SIGNED="${APK%.apk}-signed.apk"
"$BT/zipalign" -p -f 4 "$APK" "${APK%.apk}-aligned.apk"
"$BT/apksigner" sign --ks "$KEYSTORE" --ks-pass pass:android \
    --ks-key-alias androiddebugkey --key-pass pass:android \
    --out "$SIGNED" "${APK%.apk}-aligned.apk"
rm -f "${APK%.apk}-aligned.apk"

log "APK (debug-signed): $SIGNED"
echo "Install with: adb install -r \"$SIGNED\""
