// GPS L1 C/A signal model.
//
// Data types and functions ported from GPS-SDR-SIM (gpssim.h / gpssim.c)
// Copyright (c) 2015-2025 Takuji Ebinuma
// Distributed under the MIT License (see THIRD_PARTY_NOTICES.md).
//
// The algorithms are kept as in the original so that the generated samples
// stay bit-identical to gps-sdr-sim for the same inputs. Preprocessor macros
// were turned into constants inside the gpssim namespace.
#pragma once

#include <cstdint>

namespace gpssim {

constexpr int MAX_SAT = 32;     // Maximum number of satellites in RINEX file
constexpr int MAX_CHAN = 16;    // Maximum number of channels we simulate
constexpr int N_SBF = 5;        // 5 subframes per frame
constexpr int N_DWRD_SBF = 10;  // 10 words per subframe
constexpr int N_DWRD = (N_SBF + 1) * N_DWRD_SBF; // Subframe word buffer size
constexpr int CA_SEQ_LEN = 1023; // C/A code sequence length

constexpr double SECONDS_IN_WEEK = 604800.0;
constexpr double SECONDS_IN_HALF_WEEK = 302400.0;
constexpr double SECONDS_IN_DAY = 86400.0;
constexpr double SECONDS_IN_HOUR = 3600.0;
constexpr double SECONDS_IN_MINUTE = 60.0;

constexpr double POW2_M5 = 0.03125;
constexpr double POW2_M19 = 1.907348632812500e-6;
constexpr double POW2_M29 = 1.862645149230957e-9;
constexpr double POW2_M31 = 4.656612873077393e-10;
constexpr double POW2_M33 = 1.164153218269348e-10;
constexpr double POW2_M43 = 1.136868377216160e-13;
constexpr double POW2_M55 = 2.775557561562891e-17;

constexpr double POW2_M50 = 8.881784197001252e-016;
constexpr double POW2_M30 = 9.313225746154785e-010;
constexpr double POW2_M27 = 7.450580596923828e-009;
constexpr double POW2_M24 = 5.960464477539063e-008;

// Conventional values employed in GPS ephemeris model (ICD-GPS-200)
constexpr double GM_EARTH = 3.986005e14;
constexpr double OMEGA_EARTH = 7.2921151467e-5;
constexpr double PI = 3.1415926535898;

constexpr double WGS84_RADIUS = 6378137.0;
constexpr double WGS84_ECCENTRICITY = 0.0818191908426;

constexpr double R2D = 57.2957795131;

constexpr double SPEED_OF_LIGHT = 2.99792458e8;
constexpr double LAMBDA_L1 = 0.190293672798365;

constexpr double CARR_FREQ = 1575.42e6; // GPS L1 carrier frequency
constexpr double CODE_FREQ = 1.023e6;   // C/A code frequency
constexpr double CARR_TO_CODE = 1.0 / 1540.0;

struct gpstime_t
{
    int week;   // GPS week number (since January 1980)
    double sec; // second inside the GPS week
};

struct datetime_t
{
    int y;
    int m;
    int d;
    int hh;
    int mm;
    double sec;
};

struct ephem_t
{
    int vflg;       // Valid flag
    datetime_t t;
    gpstime_t toc;  // Time of Clock
    gpstime_t toe;  // Time of Ephemeris
    int iodc;       // Issue of Data, Clock
    int iode;       // Issue of Data, Ephemeris
    double deltan;  // Delta-N (radians/sec)
    double cuc;     // Cuc (radians)
    double cus;     // Cus (radians)
    double cic;     // Correction to inclination cos (radians)
    double cis;     // Correction to inclination sin (radians)
    double crc;     // Correction to radius cos (meters)
    double crs;     // Correction to radius sin (meters)
    double ecc;     // Eccentricity
    double sqrta;   // sqrt(A) (sqrt(m))
    double m0;      // Mean anomaly (radians)
    double omg0;    // Longitude of the ascending node (radians)
    double inc0;    // Inclination (radians)
    double aop;
    double omgdot;  // Omega dot (radians/s)
    double idot;    // IDOT (radians/s)
    double af0;     // Clock offset (seconds)
    double af1;     // rate (sec/sec)
    double af2;     // acceleration (sec/sec^2)
    double tgd;     // Group delay L2 bias
    int svhlth;
    int codeL2;
    // Working variables follow
    double n;       // Mean motion (average angular velocity)
    double sq1e2;   // sqrt(1-e^2)
    double A;       // Semi-major axis
    double omgkdot; // OmegaDot-OmegaEdot
};

struct ionoutc_t
{
    int enable;
    int vflg;
    double alpha0, alpha1, alpha2, alpha3;
    double beta0, beta1, beta2, beta3;
    double A0, A1;
    int dtls, tot, wnt;
    int dtlsf, dn, wnlsf;
    int leapen; // enable custom leap event
};

struct range_t
{
    gpstime_t g;
    double range; // pseudorange
    double rate;
    double d;     // geometric distance
    double azel[2];
    double iono_delay;
};

struct channel_t
{
    int prn;               // PRN number
    int ca[CA_SEQ_LEN];    // C/A sequence
    double f_carr;         // Carrier frequency
    double f_code;         // Code frequency
    unsigned int carr_phase; // Carrier phase
    int carr_phasestep;    // Carrier phase step
    double code_phase;     // Code phase
    gpstime_t g0;          // GPS time at start
    unsigned long sbf[5][N_DWRD_SBF]; // current subframe
    unsigned long dwrd[N_DWRD];       // Data words of sub-frame
    int iword;             // initial word
    int ibit;              // initial bit
    int icode;             // initial code
    int dataBit;           // current data bit
    int codeCA;            // current C/A code
    double azel[2];
    range_t rho0;
};

extern const int sinTable512[512];
extern const int cosTable512[512];
extern const double ant_pat_db[37];

void subVect(double *y, const double *x1, const double *x2);
double normVect(const double *x);
double dotProd(const double *x1, const double *x2);
void codegen(int *ca, int prn);
void date2gps(const datetime_t *t, gpstime_t *g);
void gps2date(const gpstime_t *g, datetime_t *t);
void xyz2llh(const double *xyz, double *llh);
void llh2xyz(const double *llh, double *xyz);
void ltcmat(const double *llh, double t[3][3]);
void ecef2neu(const double *xyz, double t[3][3], double *neu);
void neu2azel(double *azel, const double *neu);
void satpos(ephem_t eph, gpstime_t g, double *pos, double *vel, double *clk);
void eph2sbf(const ephem_t eph, const ionoutc_t ionoutc, unsigned long sbf[5][N_DWRD_SBF]);
unsigned long countBits(unsigned long v);
unsigned long computeChecksum(unsigned long source, int nib);
double subGpsTime(gpstime_t g1, gpstime_t g0);
gpstime_t incGpsTime(gpstime_t g0, double dt);
double ionosphericDelay(const ionoutc_t *ionoutc, gpstime_t g, double *llh, double *azel);
void computeRange(range_t *rho, ephem_t eph, ionoutc_t *ionoutc, gpstime_t g, double xyz[]);
void computeCodePhase(channel_t *chan, range_t rho1, double dt);
int generateNavMsg(gpstime_t g, channel_t *chan, int init);
int checkSatVisibility(ephem_t eph, gpstime_t g, double *xyz, double elvMask, double *azel);

// Fills the working variables (A, n, sq1e2, omgkdot) after the orbit
// parameters are set, exactly as readRinexNavAll() does.
void updateWorkingVariables(ephem_t &eph);

} // namespace gpssim
