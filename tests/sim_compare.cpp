// Generates I/Q samples with the GPSGen core using the same inputs as
// gps-sdr-sim, so that both outputs can be compared byte for byte.
//
//   sim_compare -e brdc0010.22n -l 43.7,7.25,100 -d 30 -o out.bin
//   sim_compare -e brdc0010.22n -u circle.csv -d 30 -o out.bin
//   sim_compare -e nav.rnx[.gz] -l lat,lon,h -t YYYY/MM/DD,hh:mm:ss -d 60 -o out.bin
//
// Options -b 16 writes 16-bit samples, -s sets the sample rate.

#include "EphemerisStore.h"
#include "GpsCore.h"
#include "GpsSimulator.h"
#include "Gzip.h"
#include "RinexNav.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace gpssim;

static bool readFile(const char *path, std::string &out)
{
    std::ifstream f(path, std::ios::binary);
    if (!f)
        return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

int main(int argc, char **argv)
{
    std::vector<std::string> navFiles;
    std::string motion, out = "out.bin";
    double llh[3] = {35.681298 / R2D, 139.766247 / R2D, 10.0};
    bool haveStart = false;
    datetime_t t0{};
    double duration = 30.0, fs = 2.6e6;
    int bits = 8;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() { return i + 1 < argc ? argv[++i] : (char *)""; };
        if (a == "-e")
            navFiles.push_back(next());
        else if (a == "-l") {
            double la, lo, h;
            sscanf(next(), "%lf,%lf,%lf", &la, &lo, &h);
            llh[0] = la / R2D;
            llh[1] = lo / R2D;
            llh[2] = h;
        } else if (a == "-u")
            motion = next();
        else if (a == "-t") {
            sscanf(next(), "%d/%d/%d,%d:%d:%lf", &t0.y, &t0.m, &t0.d, &t0.hh, &t0.mm, &t0.sec);
            haveStart = true;
        } else if (a == "-d")
            duration = atof(next());
        else if (a == "-o")
            out = next();
        else if (a == "-s")
            fs = atof(next());
        else if (a == "-b")
            bits = atoi(next());
    }

    gnss::EphemerisStore store;
    for (const std::string &p : navFiles) {
        std::string data, err;
        if (!readFile(p.c_str(), data)) {
            fprintf(stderr, "cannot read %s\n", p.c_str());
            return 1;
        }
        if (gnss::isGzip(data)) {
            std::string raw;
            if (!gnss::gunzip(data, raw, &err)) {
                fprintf(stderr, "%s: %s\n", p.c_str(), err.c_str());
                return 1;
            }
            data.swap(raw);
        }
        gnss::NavData nav;
        if (!gnss::parseRinexNav(data, nav, &err)) {
            fprintf(stderr, "%s: %s\n", p.c_str(), err.c_str());
            return 1;
        }
        fprintf(stderr, "%s: RINEX %d, %zu GPS records, %d skipped\n", p.c_str(), nav.version, nav.ephemerides.size(),
                nav.skippedRecords);
        store.add(nav);
    }
    store.finalize();
    if (store.isEmpty())
        return 1;
    fprintf(stderr, "%zu sets, %d satellites\n", store.realSets().size(), store.satelliteCount());

    std::vector<std::array<double, 3>> xyz;
    if (!motion.empty()) {
        std::ifstream f(motion);
        std::string line;
        while (std::getline(f, line)) {
            double t, x, y, z;
            if (sscanf(line.c_str(), "%lf,%lf,%lf,%lf", &t, &x, &y, &z) == 4)
                xyz.push_back({x, y, z});
        }
    } else {
        double p[3];
        llh2xyz(llh, p);
        xyz.push_back({p[0], p[1], p[2]});
    }

    gpstime_t g0 = store.firstTime();
    if (haveStart)
        date2gps(&t0, &g0);

    gnss::EphemerisTimeline timeline(store);
    gnss::GpsSimulator sim;
    std::string err;
    if (!sim.start(&timeline, store.ionoutc(g0), g0, xyz[0].data(), fs, &err)) {
        fprintf(stderr, "start failed: %s\n", err.c_str());
        return 1;
    }
    fprintf(stderr, "start %d:%.1f shift %.0f s, %d visible\n", g0.week, g0.sec, sim.ephemerisShift(), sim.visibleCount());

    FILE *fp = fopen(out.c_str(), "wb");
    const int n = sim.samplesPerEpoch();
    std::vector<int8_t> b8(2 * n);
    std::vector<int16_t> b16(2 * n);
    int numd = static_cast<int>(duration * 10.0 + 0.5);
    if (!motion.empty() && numd > static_cast<int>(xyz.size()))
        numd = static_cast<int>(xyz.size());
    for (int iumd = 1; iumd < numd; ++iumd) {
        const double *p = motion.empty() ? xyz[0].data() : xyz[iumd].data();
        if (bits == 16) {
            sim.generateEpoch16(p, b16.data());
            fwrite(b16.data(), 2, b16.size(), fp);
        } else {
            sim.generateEpoch(p, b8.data());
            fwrite(b8.data(), 1, b8.size(), fp);
        }
    }
    fclose(fp);
    for (const auto &s : sim.satellites())
        fprintf(stderr, "PRN %02d az %6.1f el %5.1f level %5.1f dB %s\n", s.prn, s.azimuthDeg, s.elevationDeg, s.levelDb,
                s.active ? "" : "(muted)");
    return 0;
}
