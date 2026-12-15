// RINEX navigation file reader (GPS LNAV records only).
//
// Supports RINEX 2.x GPS navigation files (brdc*.n), RINEX 3.x mixed
// navigation files (e.g. BRDC00WRD_S_*_MN.rnx) and RINEX 4.x files, where
// GPS LNAV ephemerides and Klobuchar parameters are stored as "> EPH" and
// "> ION" records. Records of other constellations are skipped.
#pragma once

#include "GpsCore.h"

#include <string>
#include <vector>

namespace gnss {

struct GpsEphemeris
{
    int prn = 0; // 1..32
    gpssim::ephem_t eph{};
};

struct NavData
{
    int version = 0; // major RINEX version (2, 3 or 4)
    std::vector<GpsEphemeris> ephemerides; // valid GPS ephemerides, file order

    bool hasAlpha = false;
    bool hasBeta = false;
    bool hasUtc = false;
    bool hasLeap = false;
    double alpha[4] = {0, 0, 0, 0};
    double beta[4] = {0, 0, 0, 0};
    double A0 = 0.0;
    double A1 = 0.0;
    int tot = 0;
    int wnt = 0;
    int leapSeconds = 0;

    int skippedRecords = 0; // records of other systems / message types
    int rejectedGps = 0;    // GPS records with unreadable or implausible values
};

// Parses the content of a (decompressed) RINEX navigation file.
// Returns false and sets *error when the content is not a usable file.
bool parseRinexNav(const std::string &text, NavData &out, std::string *error);

} // namespace gnss
