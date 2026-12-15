// Cross-checks the RINEX reader: the same GPS ephemerides read from files of
// different versions (2, 3, 4) or producers must give identical values.
//
//   rinex_test fileA fileB [fileC ...]
//
// Prints a summary per file and the largest relative difference between
// records that share PRN, toc and IODE across files. Exit code 1 on mismatch.

#include "EphemerisStore.h"
#include "Gzip.h"
#include "RinexNav.h"

#include <clocale>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <tuple>

using namespace gnss;

static bool load(const char *path, NavData &nav)
{
    std::ifstream f(path, std::ios::binary);
    std::ostringstream ss;
    ss << f.rdbuf();
    std::string data = ss.str(), err;
    if (isGzip(data)) {
        std::string raw;
        if (!gunzip(data, raw, &err)) {
            printf("%s: gunzip: %s\n", path, err.c_str());
            return false;
        }
        data.swap(raw);
    }
    if (!parseRinexNav(data, nav, &err)) {
        printf("%s: %s\n", path, err.c_str());
        return false;
    }
    return true;
}

int main(int argc, char **argv)
{
    // Qt applications run with the system locale: parse under a locale whose
    // decimal separator is a comma when one is installed (regression test).
    const char *numeric = nullptr;
    for (const char *loc : {"fr_FR.UTF-8", "fr_FR.utf8", "de_DE.UTF-8", "de_DE.utf8"}) {
        if (std::setlocale(LC_ALL, loc)) {
            numeric = loc;
            break;
        }
    }
    printf("numeric locale: %s (decimal point '%s')\n\n", numeric ? numeric : "C",
           std::localeconv()->decimal_point);
    using Key = std::tuple<int, int, long, int>;
    std::map<Key, std::pair<int, gpssim::ephem_t>> seen;
    double worst = 0.0;
    int compared = 0;
    bool ok = true;

    for (int i = 1; i < argc; ++i) {
        NavData nav;
        if (!load(argv[i], nav)) {
            ok = false;
            continue;
        }
        EphemerisStore store;
        store.add(nav);
        store.finalize();
        printf("%s\n  RINEX %d: %zu GPS LNAV records, %d skipped, %d satellites, %zu sets, leap %s%d, "
               "iono %s, UTC %s\n",
               argv[i], nav.version, nav.ephemerides.size(), nav.skippedRecords, store.satelliteCount(),
               store.realSets().size(), nav.hasLeap ? "" : "(default) ", store.leapSeconds(),
               nav.hasAlpha && nav.hasBeta ? "yes" : "no", nav.hasUtc ? "yes" : "no");
        if (nav.hasAlpha)
            printf("  alpha %.4e %.4e %.4e %.4e  beta %.4e %.4e %.4e %.4e\n", nav.alpha[0], nav.alpha[1], nav.alpha[2],
                   nav.alpha[3], nav.beta[0], nav.beta[1], nav.beta[2], nav.beta[3]);

        for (const GpsEphemeris &r : nav.ephemerides) {
            const Key k{r.prn, r.eph.toc.week, std::lround(r.eph.toc.sec), r.eph.iode};
            auto it = seen.find(k);
            if (it == seen.end()) {
                seen[k] = {i, r.eph};
                continue;
            }
            if (it->second.first == i)
                continue;
            const gpssim::ephem_t &a = it->second.second, &b = r.eph;
            const double va[] = {a.af0, a.af1, a.af2, a.crs, a.deltan, a.m0, a.cuc, a.ecc, a.cus, a.sqrta,
                                 a.toe.sec, a.cic, a.omg0, a.cis, a.inc0, a.crc, a.aop, a.omgdot, a.idot, a.tgd};
            const double vb[] = {b.af0, b.af1, b.af2, b.crs, b.deltan, b.m0, b.cuc, b.ecc, b.cus, b.sqrta,
                                 b.toe.sec, b.cic, b.omg0, b.cis, b.inc0, b.crc, b.aop, b.omgdot, b.idot, b.tgd};
            for (size_t f = 0; f < sizeof(va) / sizeof(va[0]); ++f) {
                const double scale = std::max(std::fabs(va[f]), std::fabs(vb[f]));
                const double rel = scale > 0 ? std::fabs(va[f] - vb[f]) / scale : 0.0;
                if (rel > worst)
                    worst = rel;
            }
            if (a.toe.week != b.toe.week || a.iodc != b.iodc || a.svhlth != b.svhlth || a.codeL2 != b.codeL2)
                ok = false;
            ++compared;
        }
    }
    printf("\nrecords compared across files: %d, worst relative difference: %.3g\n", compared, worst);
    if (compared > 0 && worst > 1e-9)
        ok = false;
    printf("%s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
