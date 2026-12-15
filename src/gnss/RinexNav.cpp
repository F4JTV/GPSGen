#include "RinexNav.h"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <locale>
#include <sstream>

namespace gnss {
namespace {

using gpssim::ephem_t;

// Splits text into lines without the line terminators.
std::vector<std::string> splitLines(const std::string &text)
{
    std::vector<std::string> lines;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos)
            end = text.size();
        size_t len = end - pos;
        if (len > 0 && text[pos + len - 1] == '\r')
            --len;
        lines.emplace_back(text, pos, len);
        pos = end + 1;
    }
    return lines;
}

// Reads a floating point field at [col, col + width). 'D' exponents are accepted.
double field(const std::string &line, size_t col, size_t width, bool *present = nullptr)
{
    if (present)
        *present = false;
    if (col >= line.size())
        return 0.0;
    std::string s = line.substr(col, width);
    bool any = false;
    for (char &c : s) {
        if (c == 'D' || c == 'd')
            c = 'E';
        if (!std::isspace(static_cast<unsigned char>(c)))
            any = true;
    }
    if (!any)
        return 0.0;
    if (present)
        *present = true;
    // Not strtod(): its decimal separator follows the C locale, which Qt
    // sets from the environment (a French system expects ',' and would read
    // 5.153641300201E+03 as 5). A stream fixed to the classic locale parses
    // exactly as strtod does in the "C" locale.
    thread_local std::istringstream in = [] {
        std::istringstream i;
        i.imbue(std::locale::classic());
        return i;
    }();
    in.clear();
    in.str(s);
    double v = 0.0;
    in >> v;
    return in.fail() ? 0.0 : v;
}

int intField(const std::string &line, size_t col, size_t width)
{
    if (col >= line.size())
        return 0;
    return std::atoi(line.substr(col, width).c_str());
}

bool headerLabel(const std::string &line, const char *label)
{
    return line.size() > 60 && line.compare(60, std::strlen(label), label) == 0;
}

bool isRecordStart3(const std::string &line)
{
    return line.size() >= 3 && std::isalpha(static_cast<unsigned char>(line[0]))
        && std::isdigit(static_cast<unsigned char>(line[1])) && std::isdigit(static_cast<unsigned char>(line[2]));
}

// Fills ephemeris fields from the 8 lines of a GPS record.
// 'off' is 0 for RINEX 2 and 1 for RINEX 3/4 (data columns shifted by one).
bool parseGpsRecord(const std::vector<std::string> &L, size_t i, int version, GpsEphemeris &rec)
{
    ephem_t &e = rec.eph;
    if (i + 7 >= L.size())
        return false;
    const std::string &l0 = L[i];
    const size_t off = version >= 3 ? 1 : 0;

    std::memset(&e, 0, sizeof(e));
    int prn;
    gpssim::datetime_t t{};
    if (version >= 3) {
        prn = intField(l0, 1, 2);
        t.y = intField(l0, 4, 4);
        t.m = intField(l0, 9, 2);
        t.d = intField(l0, 12, 2);
        t.hh = intField(l0, 15, 2);
        t.mm = intField(l0, 18, 2);
        t.sec = field(l0, 21, 2);
    } else {
        prn = intField(l0, 0, 2);
        int yy = intField(l0, 3, 2);
        t.y = yy + (yy < 80 ? 2000 : 1900);
        t.m = intField(l0, 6, 2);
        t.d = intField(l0, 9, 2);
        t.hh = intField(l0, 12, 2);
        t.mm = intField(l0, 15, 2);
        t.sec = field(l0, 17, 5);
    }
    if (prn < 1 || prn > gpssim::MAX_SAT || t.m < 1 || t.m > 12 || t.d < 1 || t.d > 31)
        return false;

    const size_t c1 = 3 + off, c2 = 22 + off, c3 = 41 + off, c4 = 60 + off;
    gpssim::gpstime_t g;
    gpssim::date2gps(&t, &g);

    e.t = t;
    e.toc = g;
    e.af0 = field(l0, c2, 19);
    e.af1 = field(l0, c3, 19);
    e.af2 = field(l0, c4, 19);

    const std::string &b1 = L[i + 1];
    e.iode = static_cast<int>(field(b1, c1, 19));
    e.crs = field(b1, c2, 19);
    e.deltan = field(b1, c3, 19);
    e.m0 = field(b1, c4, 19);

    const std::string &b2 = L[i + 2];
    e.cuc = field(b2, c1, 19);
    e.ecc = field(b2, c2, 19);
    e.cus = field(b2, c3, 19);
    e.sqrta = field(b2, c4, 19);

    const std::string &b3 = L[i + 3];
    e.toe.sec = field(b3, c1, 19);
    e.cic = field(b3, c2, 19);
    e.omg0 = field(b3, c3, 19);
    e.cis = field(b3, c4, 19);

    const std::string &b4 = L[i + 4];
    e.inc0 = field(b4, c1, 19);
    e.crc = field(b4, c2, 19);
    e.aop = field(b4, c3, 19);
    e.omgdot = field(b4, c4, 19);

    const std::string &b5 = L[i + 5];
    e.idot = field(b5, c1, 19);
    e.codeL2 = static_cast<int>(field(b5, c2, 19));
    e.toe.week = static_cast<int>(field(b5, c3, 19));

    const std::string &b6 = L[i + 6];
    e.svhlth = static_cast<int>(field(b6, c2, 19));
    if ((e.svhlth > 0) && (e.svhlth < 32))
        e.svhlth += 32; // Set MSB to 1 (as gps-sdr-sim)
    e.tgd = field(b6, c3, 19);
    e.iodc = static_cast<int>(field(b6, c4, 19));

    // Basic sanity checks: GPS orbit, plausible week number.
    if (e.sqrta < 5000.0 || e.sqrta > 5300.0 || e.ecc < 0.0 || e.ecc > 0.1)
        return false;
    if (e.toe.week < 1000 || e.toe.week > 5000)
        return false;

    // The week number "goes with TOE", but some writers store the week of
    // toc instead. Keep toe within half a week of toc.
    const double dt = e.toe.sec - e.toc.sec + (e.toe.week - e.toc.week) * gpssim::SECONDS_IN_WEEK;
    if (dt > gpssim::SECONDS_IN_HALF_WEEK)
        e.toe.week -= 1;
    else if (dt < -gpssim::SECONDS_IN_HALF_WEEK)
        e.toe.week += 1;

    e.vflg = 1;
    gpssim::updateWorkingVariables(e);
    rec.prn = prn;
    return true;
}

void parseHeader3(const std::string &line, NavData &out)
{
    if (headerLabel(line, "IONOSPHERIC CORR")) {
        if (line.compare(0, 4, "GPSA") == 0) {
            for (int k = 0; k < 4; ++k)
                out.alpha[k] = field(line, 5 + 12 * k, 12);
            out.hasAlpha = true;
        } else if (line.compare(0, 4, "GPSB") == 0) {
            for (int k = 0; k < 4; ++k)
                out.beta[k] = field(line, 5 + 12 * k, 12);
            out.hasBeta = true;
        }
    } else if (headerLabel(line, "TIME SYSTEM CORR")) {
        if (line.compare(0, 4, "GPUT") == 0) {
            out.A0 = field(line, 5, 17);
            out.A1 = field(line, 22, 16);
            out.tot = intField(line, 38, 7);
            out.wnt = intField(line, 45, 5);
            out.hasUtc = true;
        }
    } else if (headerLabel(line, "LEAP SECONDS")) {
        out.leapSeconds = intField(line, 0, 6);
        out.hasLeap = true;
    }
}

void parseHeader2(const std::string &line, NavData &out)
{
    if (headerLabel(line, "ION ALPHA")) {
        for (int k = 0; k < 4; ++k)
            out.alpha[k] = field(line, 2 + 12 * k, 12);
        out.hasAlpha = true;
    } else if (headerLabel(line, "ION BETA")) {
        for (int k = 0; k < 4; ++k)
            out.beta[k] = field(line, 2 + 12 * k, 12);
        out.hasBeta = true;
    } else if (headerLabel(line, "DELTA-UTC")) {
        out.A0 = field(line, 3, 19);
        out.A1 = field(line, 22, 19);
        out.tot = intField(line, 41, 9);
        out.wnt = intField(line, 50, 9);
        out.hasUtc = true;
    } else if (headerLabel(line, "LEAP SECONDS")) {
        out.leapSeconds = intField(line, 0, 6);
        out.hasLeap = true;
    }
}

} // namespace

bool parseRinexNav(const std::string &text, NavData &out, std::string *error)
{
    out = NavData();
    const std::vector<std::string> L = splitLines(text);
    if (L.empty() || !headerLabel(L[0], "RINEX VERSION / TYPE")) {
        if (error)
            *error = "not a RINEX file (missing RINEX VERSION / TYPE)";
        return false;
    }
    const double ver = field(L[0], 0, 9);
    out.version = static_cast<int>(ver);
    const char fileType = L[0].size() > 20 ? L[0][20] : ' ';
    const char sys = L[0].size() > 40 ? L[0][40] : ' ';
    if (out.version < 2 || out.version > 4 || (fileType != 'N' && fileType != 'n')) {
        if (error)
            *error = "unsupported RINEX file (version " + std::to_string(ver) + ", type " + fileType + ")";
        return false;
    }
    if (out.version >= 3 && sys != 'G' && sys != 'M' && sys != ' ') {
        if (error)
            *error = std::string("navigation file holds no GPS data (system ") + sys + ")";
        return false;
    }

    size_t i = 1;
    bool headerEnd = false;
    for (; i < L.size(); ++i) {
        if (headerLabel(L[i], "END OF HEADER")) {
            headerEnd = true;
            ++i;
            break;
        }
        if (out.version == 2)
            parseHeader2(L[i], out);
        else
            parseHeader3(L[i], out);
    }
    if (!headerEnd) {
        if (error)
            *error = "RINEX header has no END OF HEADER line";
        return false;
    }

    while (i < L.size()) {
        const std::string &line = L[i];
        if (line.empty()) {
            ++i;
            continue;
        }
        if (out.version == 2) {
            GpsEphemeris e;
            if (parseGpsRecord(L, i, 2, e))
                out.ephemerides.push_back(e);
            else
                ++out.rejectedGps;
            i += 8;
            continue;
        }
        if (out.version >= 4 && line[0] == '>') {
            // "> EPH G01 LNAV", "> ION G01 LNAV", "> STO ...", "> EOP ..."
            const std::string type = line.size() >= 5 ? line.substr(2, 3) : std::string();
            const char s = line.size() > 6 ? line[6] : ' ';
            const std::string msg = line.size() > 10 ? line.substr(10, 4) : std::string();
            ++i;
            if (type == "EPH" && s == 'G' && msg == "LNAV") {
                GpsEphemeris e;
                if (i < L.size() && isRecordStart3(L[i]) && parseGpsRecord(L, i, 4, e)) {
                    out.ephemerides.push_back(e);
                    i += 8;
                } else {
                    ++out.rejectedGps;
                }
            } else if (type == "ION" && s == 'G' && msg == "LNAV" && i + 2 < L.size()) {
                // Klobuchar: epoch + alpha0..2 / alpha3 beta0..2 / beta3
                out.alpha[0] = field(L[i], 23, 19);
                out.alpha[1] = field(L[i], 42, 19);
                out.alpha[2] = field(L[i], 61, 19);
                out.alpha[3] = field(L[i + 1], 4, 19);
                out.beta[0] = field(L[i + 1], 23, 19);
                out.beta[1] = field(L[i + 1], 42, 19);
                out.beta[2] = field(L[i + 1], 61, 19);
                out.beta[3] = field(L[i + 2], 4, 19);
                out.hasAlpha = out.hasBeta = true;
                i += 3;
            } else {
                ++out.skippedRecords;
            }
            // Skip any remaining lines of this record
            while (i < L.size() && !L[i].empty() && L[i][0] != '>')
                ++i;
            continue;
        }
        if (isRecordStart3(line)) {
            if (line[0] == 'G') {
                GpsEphemeris e;
                if (parseGpsRecord(L, i, 3, e)) {
                    out.ephemerides.push_back(e);
                    i += 8;
                    continue;
                }
                ++out.rejectedGps;
            } else {
                ++out.skippedRecords;
            }
            ++i;
            // Continuation lines of any system start with spaces
            while (i < L.size() && !L[i].empty() && L[i][0] == ' ')
                ++i;
            continue;
        }
        ++i; // unexpected line, ignore
    }

    if (out.ephemerides.empty()) {
        if (error)
            *error = out.rejectedGps > 0
                ? "all " + std::to_string(out.rejectedGps) + " GPS records were rejected (unreadable or implausible values)"
                : std::string("no GPS ephemeris found in navigation file");
        return false;
    }
    return true;
}

} // namespace gnss
