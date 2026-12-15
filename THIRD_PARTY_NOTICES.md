# Third-party notices

## GPS-SDR-SIM

The GPS signal model (`src/gnss/GpsCore.*`, and the generation loop in
`src/gnss/GpsSimulator.cpp`) is derived from GPS-SDR-SIM,
https://github.com/osqzss/gps-sdr-sim

```
Copyright (c) 2015-2025 Takuji Ebinuma

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

## tinf

`third_party/tinf` (gzip decompression of RINEX files),
https://github.com/jibsen/tinf — Copyright (c) 2003-2019 Joergen Ibsen,
zlib License (see `third_party/tinf/LICENSE`).

## libhackrf

Loaded at run time (not linked). GPL-2.0, https://github.com/greatscottgadgets/hackrf.
The Android build adds `hackrf_open_by_fd()` (see `packaging/android/patch_libhackrf.py`).

## Qt

Qt 6 is used under the GNU LGPL v3, https://www.qt.io/licensing/.

## Data

- Map tiles: © OpenStreetMap contributors, https://www.openstreetmap.org/copyright
- GPS broadcast ephemerides: IGS, from the BKG GNSS Data Center, https://igs.bkg.bund.de
