#include "EphemerisStore.h"

#include <algorithm>
#include <cmath>

namespace gnss {

using gpssim::ephem_t;
using gpssim::gpstime_t;
using gpssim::incGpsTime;
using gpssim::subGpsTime;

namespace {
constexpr double kSetWindow = gpssim::SECONDS_IN_HOUR;   // gps-sdr-sim grouping / selection window
constexpr double kCarryOver = 2.0 * gpssim::SECONDS_IN_HOUR; // max |toe - set start| to fill a gap
constexpr int kMaxDayShift = 60;
} // namespace

int EphemerisSet::validCount() const
{
    int n = 0;
    for (const auto &e : eph)
        n += e.vflg == 1 ? 1 : 0;
    return n;
}

void EphemerisStore::clear()
{
    *this = EphemerisStore();
}

void EphemerisStore::add(const NavData &nav)
{
    for (const GpsEphemeris &r : nav.ephemerides) {
        // Merged files repeat the same record received by many stations.
        bool dup = false;
        for (const GpsEphemeris &o : m_all) {
            if (o.prn == r.prn && o.eph.toc.week == r.eph.toc.week && std::fabs(o.eph.toc.sec - r.eph.toc.sec) < 0.5
                && o.eph.iode == r.eph.iode) {
                dup = true;
                break;
            }
        }
        if (!dup)
            m_all.push_back(r);
    }
    if (nav.hasAlpha && !m_hasAlpha) {
        std::copy(nav.alpha, nav.alpha + 4, m_alpha);
        m_hasAlpha = true;
    }
    if (nav.hasBeta && !m_hasBeta) {
        std::copy(nav.beta, nav.beta + 4, m_beta);
        m_hasBeta = true;
    }
    if (nav.hasUtc && !m_hasUtc) {
        m_A0 = nav.A0;
        m_A1 = nav.A1;
        m_tot = nav.tot;
        m_wnt = nav.wnt;
        m_hasUtc = true;
    }
    if (nav.hasLeap && !m_hasLeap) {
        m_leap = nav.leapSeconds;
        m_hasLeap = true;
    }
}

void EphemerisStore::finalize()
{
    m_sets.clear();
    if (m_all.empty())
        return;

    std::vector<GpsEphemeris> items = m_all;
    std::stable_sort(items.begin(), items.end(), [](const GpsEphemeris &a, const GpsEphemeris &b) {
        return subGpsTime(a.eph.toc, b.eph.toc) < 0.0;
    });

    // Group as gps-sdr-sim: a new set starts when toc is more than one hour
    // after the first toc of the current set. Later records win.
    gpstime_t g0 = items.front().eph.toc;
    m_sets.emplace_back();
    m_sets.back().start = g0;
    for (const GpsEphemeris &r : items) {
        if (subGpsTime(r.eph.toc, g0) > kSetWindow) {
            g0 = r.eph.toc;
            m_sets.emplace_back();
            m_sets.back().start = g0;
        }
        m_sets.back().eph[r.prn - 1] = r.eph;
    }

    // Reference time of a set: toc of its first valid satellite, which is
    // what gps-sdr-sim uses both to select the initial set and to decide
    // when to move to the next one.
    for (EphemerisSet &set : m_sets) {
        for (const ephem_t &e : set.eph) {
            if (e.vflg == 1) {
                set.start = e.toc;
                break;
            }
        }
    }

    // Satellites uploaded at odd times may miss a set: reuse the ephemeris
    // of that satellite whose toe is closest to the set start (fit interval).
    for (EphemerisSet &set : m_sets) {
        for (int sv = 0; sv < gpssim::MAX_SAT; ++sv) {
            if (set.eph[sv].vflg == 1)
                continue;
            const ephem_t *best = nullptr;
            double bestDt = kCarryOver;
            for (const GpsEphemeris &r : items) {
                if (r.prn != sv + 1)
                    continue;
                const double dt = std::fabs(subGpsTime(r.eph.toe, set.start));
                if (dt <= bestDt) {
                    bestDt = dt;
                    best = &r.eph;
                }
            }
            if (best)
                set.eph[sv] = *best;
        }
    }
    for (int i = 0; i < static_cast<int>(m_sets.size()); ++i)
        m_sets[i].source = i;
}

int EphemerisStore::satelliteCount() const
{
    bool seen[gpssim::MAX_SAT] = {};
    for (const GpsEphemeris &r : m_all)
        seen[r.prn - 1] = true;
    return static_cast<int>(std::count(seen, seen + gpssim::MAX_SAT, true));
}

gpstime_t EphemerisStore::firstTime() const
{
    return m_sets.empty() ? gpstime_t{0, 0.0} : m_sets.front().start;
}

gpstime_t EphemerisStore::lastTime() const
{
    return m_sets.empty() ? gpstime_t{0, 0.0} : m_sets.back().start;
}

bool EphemerisStore::hasRealSetNear(const gpstime_t &t) const
{
    for (const EphemerisSet &s : m_sets) {
        const double dt = subGpsTime(s.start, t);
        if (dt >= -kSetWindow && dt < kSetWindow)
            return true;
    }
    return false;
}

gpssim::ionoutc_t EphemerisStore::ionoutc(const gpstime_t &simStart, bool ionosphere) const
{
    gpssim::ionoutc_t io{};
    io.enable = ionosphere ? 1 : 0;
    io.leapen = 0;

    // Ionospheric (Klobuchar) parameters. When the navigation file carries
    // them (IGS/DLR daily files have GPSA/GPSB), use them unchanged, so the
    // output stays identical to gps-sdr-sim. When it does not — the BKG
    // BRDC00WRD stream has no ION corrections — broadcast a nominal set rather
    // than all zeros: the model is self-consistent here (the same delay is
    // added to the ranges and removed by the receiver), and receivers that
    // reject an empty iono model (some iPhones) then see a normal message.
    if (m_hasAlpha && m_hasBeta) {
        io.alpha0 = m_alpha[0];
        io.alpha1 = m_alpha[1];
        io.alpha2 = m_alpha[2];
        io.alpha3 = m_alpha[3];
        io.beta0 = m_beta[0];
        io.beta1 = m_beta[1];
        io.beta2 = m_beta[2];
        io.beta3 = m_beta[3];
    } else {
        // Representative mid-latitude broadcast coefficients
        // (seconds, and seconds per semicircle^n).
        io.alpha0 = 1.0245e-08;
        io.alpha1 = 2.2352e-08;
        io.alpha2 = -5.9605e-08;
        io.alpha3 = -1.1921e-07;
        io.beta0 = 1.0240e+05;
        io.beta1 = 1.3107e+05;
        io.beta2 = -1.3107e+05;
        io.beta3 = -3.2768e+05;
    }
    io.dtls = leapSeconds();

    // Keep the file's UTC reference when it is close to the scenario,
    // otherwise move it next to the scenario start (multiple of 2^12 s).
    bool keepUtc = false;
    if (m_hasUtc && (m_tot % 4096) == 0) {
        const gpstime_t ref{m_wnt, static_cast<double>(m_tot)};
        keepUtc = std::fabs(subGpsTime(ref, simStart)) <= gpssim::SECONDS_IN_HALF_WEEK;
    }
    if (keepUtc) {
        io.A0 = m_A0;
        io.A1 = m_A1;
        io.tot = m_tot;
        io.wnt = m_wnt;
    } else {
        io.A0 = m_hasUtc ? m_A0 : 0.0;
        io.A1 = m_hasUtc ? m_A1 : 0.0;
        io.wnt = simStart.week;
        io.tot = static_cast<int>(std::floor(simStart.sec / 4096.0)) * 4096;
    }
    // Always broadcast subframe 4 page 18 (ionosphere + UTC + leap seconds);
    // eph2sbf fills the leap-second page with valid defaults.
    io.vflg = 1;
    return io;
}

// ---------------------------------------------------------------------------

EphemerisSet EphemerisTimeline::make(int source, double shift) const
{
    EphemerisSet s = m_store.realSets().at(source);
    s.source = source;
    s.shift = shift;
    if (shift == 0.0)
        return s;
    s.start = incGpsTime(s.start, shift);
    // Shifted copies get a different issue of data so that a receiver never
    // mixes them with a real data set carrying the same IODE.
    const long n = std::lround(shift / 7200.0);
    const int bump = static_cast<int>(((n * 37) % 256 + 256) % 256);
    for (ephem_t &e : s.eph) {
        if (e.vflg != 1)
            continue;
        e.toc = incGpsTime(e.toc, shift);
        e.toe = incGpsTime(e.toe, shift);
        gpssim::gps2date(&e.toc, &e.t);
        if (bump != 0) {
            e.iode = (e.iode + bump) & 0xFF;
            e.iodc = (e.iodc & 0x300) | e.iode;
        }
    }
    return s;
}

bool EphemerisTimeline::begin(const gpstime_t &t0, std::string *error)
{
    m_sets.clear();
    const auto &real = m_store.realSets();
    if (real.empty()) {
        if (error)
            *error = "no ephemeris loaded";
        return false;
    }
    // Prefer an unshifted set, then the closest whole-day shift (past data
    // moved forward first).
    for (int a = 0; a <= kMaxDayShift; ++a) {
        for (int sign : {1, -1}) {
            if (a == 0 && sign < 0)
                continue;
            const double shift = sign * a * gpssim::SECONDS_IN_DAY;
            for (int r = 0; r < static_cast<int>(real.size()); ++r) {
                const double dt = subGpsTime(incGpsTime(real[r].start, shift), t0);
                if (dt >= -kSetWindow && dt < kSetWindow) {
                    m_sets.push_back(make(r, shift));
                    return true;
                }
            }
        }
    }
    // The data never covers this time of day: shift the last set by a whole
    // number of 2-hour steps. The sky is then not the real one, but the
    // signal stays consistent with its navigation message.
    const int r = static_cast<int>(real.size()) - 1;
    const double shift = std::round(subGpsTime(t0, real[r].start) / 7200.0) * 7200.0;
    m_sets.push_back(make(r, shift));
    return true;
}

void EphemerisTimeline::appendNext()
{
    const auto &real = m_store.realSets();
    const EphemerisSet &last = m_sets.back();
    const gpstime_t s = last.start;
    const double lo = 600.0, hi = 3.0 * gpssim::SECONDS_IN_HOUR;

    auto pick = [&](double shift) -> int {
        int best = -1;
        double bestDt = 0.0;
        for (int r = 0; r < static_cast<int>(real.size()); ++r) {
            const double dt = subGpsTime(incGpsTime(real[r].start, shift), s);
            if (dt > lo && dt <= hi && (best < 0 || dt < bestDt)) {
                best = r;
                bestDt = dt;
            }
        }
        return best;
    };

    // Same shift first (continuous orbits), then the nearest other day shift.
    int r = pick(last.shift);
    double shift = last.shift;
    for (int a = 1; r < 0 && a <= kMaxDayShift; ++a) {
        for (int sign : {1, -1}) {
            shift = last.shift + sign * a * gpssim::SECONDS_IN_DAY;
            r = pick(shift);
            if (r >= 0)
                break;
        }
    }
    if (r < 0) {
        r = last.source;
        shift = last.shift + 7200.0;
    }
    m_sets.push_back(make(r, shift));
}

const EphemerisSet &EphemerisTimeline::set(int i)
{
    while (i >= static_cast<int>(m_sets.size()))
        appendNext();
    return m_sets[i];
}

} // namespace gnss
