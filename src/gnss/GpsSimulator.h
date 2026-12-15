// Real-time GPS L1 C/A baseband generator.
//
// This is the generation loop of gps-sdr-sim (main() in gpssim.c) turned into
// a class that produces one 0.1 s epoch at a time, so that the receiver
// position, the satellite selection and the signal level can change while
// the samples are streamed to the SDR.
//
// With default parameters the output is bit-identical to
// "gps-sdr-sim -b 8" for the same ephemeris, start time and positions.
#pragma once

#include "EphemerisStore.h"
#include "GpsCore.h"

#include <cstdint>
#include <string>
#include <vector>

namespace gnss {

struct SimParams
{
    bool pathLoss = true;          // false: hold all satellites at fixedGain
    int fixedGain = 128;           // gain when pathLoss is false (1..128)
    double attenuationDb = 0.0;    // digital attenuation applied to every satellite
    double elevationMaskDeg = 0.0; // satellites below are muted
    uint32_t mutedPrnMask = 0;     // bit (prn - 1) set: satellite muted
    int maxSatellites = 0;         // 0: no limit, otherwise the highest ones are kept
};

struct SatStatus
{
    int prn = 0;
    double azimuthDeg = 0.0;
    double elevationDeg = 0.0;
    double rangeM = 0.0;
    double dopplerHz = 0.0;
    double levelDb = 0.0; // relative to a satellite at zenith with path loss
    bool active = false;  // contributes to the signal
    bool healthy = true;
};

class GpsSimulator
{
public:
    static constexpr double kEpoch = 0.1; // seconds per generated block

    GpsSimulator();

    // Prepares the channels for a scenario starting at t0 with the receiver
    // at xyz0 (ECEF, metres). The timeline must outlive the simulator run.
    bool start(EphemerisTimeline *timeline, const gpssim::ionoutc_t &ionoutc, const gpssim::gpstime_t &t0,
               const double xyz0[3], double sampleRate, std::string *error = nullptr);

    void setParams(const SimParams &params);
    const SimParams &params() const { return m_params; }

    // Generates the next epoch. xyz is the receiver position at the end of
    // the epoch. iq receives 2 * samplesPerEpoch() interleaved values.
    void generateEpoch(const double xyz[3], int8_t *iq);
    void generateEpoch16(const double xyz[3], int16_t *iq);

    int samplesPerEpoch() const { return m_iqBuffSize; }
    double sampleRate() const { return m_sampFreq; }
    gpssim::gpstime_t startTime() const { return m_g0; }
    gpssim::gpstime_t time() const { return m_grx; } // end time of the next epoch
    double elapsed() const { return gpssim::subGpsTime(m_grx, m_g0) - kEpoch; }
    double ephemerisShift() const { return m_ephShift; }

    // Computes satellite geometry and levels for the receiver at xyz without
    // generating samples (used for the preview before transmitting).
    void evaluate(const double xyz[3]) { computeEpoch(xyz); }

    std::vector<SatStatus> satellites() const;
    int visibleCount() const { return m_nsat; }

private:
    void allocateChannel(const double *xyz);
    void refreshSelection();
    void computeEpoch(const double xyz[3]);
    void endEpoch(const double xyz[3]);
    template <typename T>
    void runSamples(T *iq);

    EphemerisTimeline *m_timeline = nullptr;
    gpssim::ionoutc_t m_ionoutc{};
    int m_ieph = 0;
    // Copy of the current set: the timeline vector may grow (and move) when
    // the next set is requested.
    gpssim::ephem_t m_eph[gpssim::MAX_SAT]{};
    bool m_haveEph = false;
    double m_ephShift = 0.0;

    gpssim::channel_t m_chan[gpssim::MAX_CHAN];
    int m_allocatedSat[gpssim::MAX_SAT];
    int m_gain[gpssim::MAX_CHAN];
    double m_level[gpssim::MAX_CHAN];
    bool m_selected[gpssim::MAX_CHAN];
    double m_antPat[37];
    int m_nsat = 0;

    gpssim::gpstime_t m_g0{};
    gpssim::gpstime_t m_grx{};
    double m_sampFreq = 2.6e6;
    double m_delt = 1.0 / 2.6e6;
    int m_iqBuffSize = 260000;

    SimParams m_params;
    double m_attFactor = 1.0;
    bool m_selectionDirty = true;
};

} // namespace gnss
