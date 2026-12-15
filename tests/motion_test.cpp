// Checks the motion model: route timing, speeds, acceleration limits, loop
// and live go-to. Prints PASS/FAIL lines; exit code 1 on failure.

#include "GpsCore.h"
#include "MotionModel.h"

#include <cmath>
#include <cstdio>

using namespace gnss;

static int failures = 0;
static void check(bool ok, const char *what)
{
    printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok)
        ++failures;
}

static double dist(const double a[3], const double b[3])
{
    return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
}

static void ecef(double lat, double lon, double h, double out[3])
{
    const double llh[3] = {lat / gpssim::R2D, lon / gpssim::R2D, h};
    gpssim::llh2xyz(llh, out);
}

int main()
{
    const double dt = 0.1;
    // Route: 2 segments of about 1 km, 36 km/h then 72 km/h
    std::vector<Waypoint> route = {{43.70, 7.25, 100, 36}, {43.709, 7.25, 100, 72}, {43.709, 7.2624, 150, 72}};
    MotionModel m;
    check(m.setRoute(route, false), "route accepted");

    double prev[3], cur[3], vPrev = 0, maxAcc = 0, maxSpeed = 0;
    m.position(prev);
    double end[3];
    ecef(43.709, 7.2624, 150, end);
    int steps = 0;
    for (; steps < 3000; ++steps) {
        m.step(dt, cur);
        const double v = dist(cur, prev) / dt;
        maxAcc = std::max(maxAcc, std::fabs(v - vPrev) / dt);
        maxSpeed = std::max(maxSpeed, v);
        vPrev = v;
        std::copy(cur, cur + 3, prev);
        if (m.state().finished && v < 0.05)
            break;
    }
    const auto st = m.state();
    printf("  route length %.1f m, finished after %.1f s, max speed %.1f km/h, max accel %.2f m/s2\n",
           st.distanceTotal, steps * dt, maxSpeed * 3.6, maxAcc);
    check(st.finished, "route finishes");
    check(dist(cur, end) < 0.5, "stops on the last waypoint");
    check(std::fabs(st.altM - 150.0) < 0.5, "altitude interpolated to last point");
    check(maxSpeed * 3.6 < 75.0 && maxSpeed * 3.6 > 68.0, "reaches the segment speed without overshoot");
    check(maxAcc < 6.0, "acceleration stays below 6 m/s2");
    // Expected duration: 1000 m at 10 m/s + ~1.0 km at 20 m/s plus smoothing lag
    const double expected = 1000.8 / 10.0 + 1112.0 / 20.0;
    check(steps * dt > expected && steps * dt < expected + 15.0, "duration matches the segment speeds");

    // Loop: after the end it continues to the first point
    MotionModel loop;
    loop.setRoute(route, true);
    bool passedStart = false;
    double start[3];
    ecef(43.70, 7.25, 100, start);
    for (int i = 0; i < 6000; ++i) {
        loop.step(dt, cur);
        if (i > 1500 && dist(cur, start) < 30.0)
            passedStart = true;
    }
    check(passedStart && !loop.state().finished, "loop returns to the first waypoint and keeps going");

    // Pause
    MotionModel p;
    p.setRoute(route, false);
    for (int i = 0; i < 300; ++i)
        p.step(dt, cur);
    p.setPaused(true);
    for (int i = 0; i < 200; ++i)
        p.step(dt, cur);
    check(p.state().speedMs < 0.1, "pause brings the receiver to a stop");

    // Static + go-to at 50 km/h over about 500 m
    MotionModel s;
    s.setStatic(43.70, 7.25, 50);
    s.goTo(43.7045, 7.25, 50, 50);
    double target[3];
    ecef(43.7045, 7.25, 50, target);
    int t = 0;
    for (; t < 2000; ++t) {
        s.step(dt, cur);
        if (dist(cur, target) < 0.5 && s.state().speedMs < 0.1)
            break;
    }
    printf("  go-to 500 m at 50 km/h reached in %.1f s\n", t * dt);
    check(t * dt > 36.0 && t * dt < 50.0, "go-to travels at the requested speed");

    // Jump
    s.goTo(43.71, 7.26, 50, 0);
    s.step(dt, cur);
    ecef(43.71, 7.26, 50, target);
    check(dist(cur, target) < 0.01, "speed 0 jumps instantly");

    printf("%s\n", failures ? "FAILED" : "ALL PASSED");
    return failures ? 1 : 0;
}
