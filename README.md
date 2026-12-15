# GPSGen

GPS L1 C/A signal simulator for the HackRF, for **wired (coaxial) tests of GPS
receivers**. It generates the signals of the GPS constellation in real time for
a fixed position or a route drawn on a map. The position, the satellite
selection and the output level can be changed while transmitting.

C++17 / Qt 6 / QML. Runs on Linux, Windows and Android.

> **Wired injection only.** Transmitting on 1575.42 MHz over the air is
> illegal in most countries and disturbs every GPS receiver around. Connect
> the HackRF TX port to the receiver input through a **DC block** (receivers
> feed their active antenna with 3–5 V) and **50–60 dB of fixed attenuation**.
> GPSGen always keeps the HackRF antenna port power off.

## Features

- **Fixed position**: tap or drag on the map, or type the coordinates and
  altitude. While transmitting, tapping the map moves the receiver there at
  a chosen speed (or instantly with speed 0).
- **Route**: waypoints placed on the map, each with its own altitude and the
  speed of the segment that starts there; optional loop; pause and resume
  while transmitting. Speed and heading changes are smoothed (a few m/s²) so
  that receivers keep tracking.
- **Satellites**: list with azimuth, elevation, level and Doppler; switch
  individual satellites off, limit the number of satellites, set a minimum
  elevation. All of it applies live.
- **Level**: HackRF TX VGA gain (0–47 dB), RF amplifier (with confirmation),
  digital attenuation (0–30 dB), realistic levels (free-space loss and antenna
  pattern by elevation) or equal levels. All of it applies live.
- **Ephemerides** downloaded automatically from the BKG GNSS Data Center
  (IGS, anonymous HTTPS): `BRDC00WRD_S` daily merged RINEX 3 files. When the
  current day is not published yet, the previous day's ephemerides are shifted
  by one day: GPS ground tracks repeat every sidereal day, so the simulated
  sky stays within a few minutes of the real one. Files are cached.
- **Time**: the signal carries the current UTC time of the computer (GPS time
  = UTC + leap seconds), or a chosen date and time.
- **Clock correction** in ppm for HackRF units without TCXO or external
  10 MHz reference; the CLKIN status is shown.
- OpenStreetMap map with an on-disk tile cache.

## Signal model

The signal generation is a port of
[GPS-SDR-SIM](https://github.com/osqzss/gps-sdr-sim) by Takuji Ebinuma
(MIT License), restructured to produce 0.1 s blocks in real time. With the
same inputs, the output is byte-identical to `gps-sdr-sim -b 8` (checked with
`tests/sim_compare`, static and dynamic scenarios, across ephemeris set
changes). Sample rate 2.6 MS/s, 8-bit I/Q. Generation runs about 14 times
faster than real time on one core of a desktop CPU.

## Using GPSGen

1. Connect the HackRF to the receiver: TX port → DC block → 50–60 dB
   attenuator → receiver antenna input.
2. Wait for the ephemerides (green dot in the header).
3. Choose *Fixed position* or *Route* and place the point(s) on the map.
4. Press **Transmit**. Start with the TX VGA gain at 0 dB and raise it until
   the receiver tracks the satellites.
5. Most receivers need a cold start (or 30–60 s) to drop the real sky they
   remember and take the simulated one.

## Building

### Linux (Ubuntu 24.04)

```sh
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-declarative-dev \
     qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts \
     qml6-module-qtquick-shapes qml6-module-qtquick-window qml6-module-qtquick-templates \
     qml6-module-qtqml-workerscript libhackrf0
packaging/linux/build_linux.sh      # build/gpsgen
packaging/linux/make_deb.sh         # gpsgen_1.0.2_amd64.deb
packaging/linux/make_appimage.sh    # GPSGen-1.0.2-x86_64.AppImage
```

The `libhackrf0` package installs the udev rule that lets a normal user open
the HackRF (re-plug it after installation).

### Windows

From the *x64 Native Tools Command Prompt for VS 2022*:

```bat
set QTDIR=C:\Qt\6.8.3\msvc2022_64
set HACKRF_DLL_DIR=C:\path\to\folder\with\hackrf.dll
packaging\windows\build_windows.bat
```

`HACKRF_DLL_DIR` must contain `hackrf.dll` and `libusb-1.0.dll` (for example
the `bin` folder of PothosSDR). The script deploys Qt, copies these DLLs and
builds the Inno Setup installer if Inno Setup 6 is installed.

### Android

Requires Qt 6.8+ for Android, the Android SDK/NDK and JDK 17:

```sh
export QT_ANDROID=~/Qt/6.8.3/android_arm64_v8a QT_HOST=~/Qt/6.8.3/gcc_64
export ANDROID_SDK_ROOT=~/Android/Sdk ANDROID_NDK_ROOT=~/Android/Sdk/ndk/26.1.10909125
packaging/android/build_android.sh
```

The script builds libusb and a libhackrf patched with `hackrf_open_by_fd()`:
a non-root Android app cannot enumerate USB devices, so the HackRF is opened
through the Android USB host API and its file descriptor is handed to
libhackrf. The first *Transmit* shows the USB permission dialog; accept it and
press *Transmit* again. A USB OTG adapter is needed, and the HackRF draws
about 500 mA from the phone.

## Test tools

Built with the desktop application (`-DGPSGEN_BUILD_TESTS=ON`, default):

- `sim_compare`: generates I/Q files with the GPSGen core using the
  gps-sdr-sim command-line conventions (`-e nav -l lat,lon,h -u motion.csv
  -t date -d seconds -b 8|16`), for byte-by-byte comparison.
- `rinex_test`: reads navigation files (RINEX 2/3/4, gzip) and checks that
  the same ephemerides read from several files are identical.
- `motion_test`: route timing, speeds, accelerations, loop, pause, go-to.
- `libhackrf_mock.so`: stand-in for libhackrf that writes the transmitted
  samples to a file:
  `GPSGEN_LIBHACKRF=build/libhackrf_mock.so MOCK_HACKRF_OUT=/tmp/tx.bin build/gpsgen`
- `tests/gnss-sdr/gpsgen_file.conf`: decodes such a file with
  [GNSS-SDR](https://gnss-sdr.org) to check the position fix.

Environment variables for testing: `GPSGEN_EPHEMERIS_URL` (base URL laid out
like the BKG server), `GPSGEN_TILE_URL` (`…/%1/%2/%3.png` = zoom/x/y),
`GPSGEN_LIBHACKRF` (path of the HackRF library).

## License

MIT (see `LICENSE`). Third-party code and data: see `THIRD_PARTY_NOTICES.md`.
