// Conversions between the system clock (UTC) and GPS time.
#pragma once

#include "../gnss/GpsCore.h"

#include <QDateTime>
#include <QString>

namespace engine {

// GPS time = UTC + leap seconds (18 s since 2017).
gpssim::gpstime_t utcToGps(const QDateTime &utc, int leapSeconds);
QDateTime gpsToUtc(const gpssim::gpstime_t &g, int leapSeconds);
QString gpsToUtcString(const gpssim::gpstime_t &g, int leapSeconds);

// Current GPS time plus 'ahead' seconds, rounded up to a multiple of 0.1 s.
gpssim::gpstime_t gpsNowRounded(int leapSeconds, double ahead);

} // namespace engine
