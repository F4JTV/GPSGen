// Ephemeris pool built from one or more RINEX navigation files, and the
// timeline of ephemeris sets used by the simulator.
//
// A "set" groups the ephemerides whose time of clock lies within one hour of
// the first one, as gps-sdr-sim does. When no set exists for the scenario
// time (for example today's file is not published yet), the timeline uses a
// set from a previous day shifted by a whole number of days. GPS ground
// tracks repeat every sidereal day, so the simulated sky stays within a few
// minutes of the real one.
#pragma once

#include "GpsCore.h"
#include "RinexNav.h"

#include <string>
#include <vector>

namespace gnss {

struct EphemerisSet
{
    gpssim::gpstime_t start{};          // earliest toc of the set (shifted)
    gpssim::ephem_t eph[gpssim::MAX_SAT]{};
    double shift = 0.0;                 // seconds added to the source set
    int source = -1;                    // index of the source (real) set
    int validCount() const;
};

class EphemerisStore
{
public:
    void clear();
    void add(const NavData &nav);
    void finalize(); // groups the ephemerides into sets; call after add()

    bool isEmpty() const { return m_sets.empty(); }
    const std::vector<EphemerisSet> &realSets() const { return m_sets; }
    int satelliteCount() const;
    gpssim::gpstime_t firstTime() const;
    gpssim::gpstime_t lastTime() const;
    int leapSeconds() const { return m_hasLeap ? m_leap : 18; }
    bool hasLeapSeconds() const { return m_hasLeap; }

    // True when a real (unshifted) set starts within one hour of t.
    bool hasRealSetNear(const gpssim::gpstime_t &t) const;

    // Iono/UTC parameters for a scenario starting at simStart. Missing values
    // are filled so that the UTC page (with the leap seconds) is always sent.
    gpssim::ionoutc_t ionoutc(const gpssim::gpstime_t &simStart, bool ionosphere = true) const;

private:
    std::vector<GpsEphemeris> m_all;
    std::vector<EphemerisSet> m_sets;
    bool m_hasAlpha = false, m_hasBeta = false, m_hasUtc = false, m_hasLeap = false;
    double m_alpha[4] = {0, 0, 0, 0}, m_beta[4] = {0, 0, 0, 0};
    double m_A0 = 0.0, m_A1 = 0.0;
    int m_tot = 0, m_wnt = 0, m_leap = 0;
};

class EphemerisTimeline
{
public:
    explicit EphemerisTimeline(const EphemerisStore &store) : m_store(store) {}

    // Chooses the first set for a scenario starting at t0.
    bool begin(const gpssim::gpstime_t &t0, std::string *error = nullptr);

    // Set i of the timeline; sets are appended on demand.
    const EphemerisSet &set(int i);
    int count() const { return static_cast<int>(m_sets.size()); }

private:
    EphemerisSet make(int source, double shift) const;
    void appendNext();

    const EphemerisStore &m_store;
    std::vector<EphemerisSet> m_sets;
};

} // namespace gnss
