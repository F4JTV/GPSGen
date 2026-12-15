#include "GpsTime.h"

#include <QTimeZone>

#include <cmath>

namespace engine {

gpssim::gpstime_t utcToGps(const QDateTime &utcIn, int leapSeconds)
{
    const QDateTime utc = utcIn.toUTC();
    const QDate d = utc.date();
    const QTime t = utc.time();
    gpssim::datetime_t dt{};
    dt.y = d.year();
    dt.m = d.month();
    dt.d = d.day();
    dt.hh = t.hour();
    dt.mm = t.minute();
    dt.sec = t.second() + t.msec() / 1000.0;
    gpssim::gpstime_t g;
    gpssim::date2gps(&dt, &g);
    return gpssim::incGpsTime(g, leapSeconds);
}

QDateTime gpsToUtc(const gpssim::gpstime_t &g, int leapSeconds)
{
    const gpssim::gpstime_t u = gpssim::incGpsTime(g, -leapSeconds);
    // GPS epoch: 1980-01-06 00:00:00
    const QDateTime epoch(QDate(1980, 1, 6), QTime(0, 0), QTimeZone::utc());
    const qint64 ms = static_cast<qint64>(std::llround((u.week * gpssim::SECONDS_IN_WEEK + u.sec) * 1000.0));
    return epoch.addMSecs(ms);
}

QString gpsToUtcString(const gpssim::gpstime_t &g, int leapSeconds)
{
    return gpsToUtc(g, leapSeconds).toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.z 'UTC'"));
}

gpssim::gpstime_t gpsNowRounded(int leapSeconds, double ahead)
{
    gpssim::gpstime_t g = utcToGps(QDateTime::currentDateTimeUtc(), leapSeconds);
    g = gpssim::incGpsTime(g, ahead);
    g.sec = std::ceil(g.sec * 10.0 - 1e-6) / 10.0;
    return gpssim::incGpsTime(g, 0.0);
}

} // namespace engine
