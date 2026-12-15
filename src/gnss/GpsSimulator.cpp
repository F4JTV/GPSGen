// Generation loop ported from GPS-SDR-SIM (gpssim.c, main()).
// Copyright (c) 2015-2025 Takuji Ebinuma, MIT License.
// Real-time restructuring and live controls for GPSGen.

#include "GpsSimulator.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace gnss {

using namespace gpssim;

GpsSimulator::GpsSimulator()
{
    std::memset(m_chan, 0, sizeof(m_chan));
    for (int &a : m_allocatedSat)
        a = -1;
    for (int i = 0; i < MAX_CHAN; ++i) {
        m_gain[i] = 0;
        m_level[i] = 0.0;
        m_selected[i] = true;
    }
    for (int i = 0; i < 37; i++)
        m_antPat[i] = pow(10.0, -ant_pat_db[i] / 20.0);
}

bool GpsSimulator::start(EphemerisTimeline *timeline, const ionoutc_t &ionoutc, const gpstime_t &t0,
                         const double xyz0[3], double sampleRate, std::string *error)
{
    m_timeline = timeline;
    m_ionoutc = ionoutc;

    // Buffer size (as gps-sdr-sim: whole number of samples per 0.1 s)
    double sampFreq = std::floor(sampleRate / 10.0);
    m_iqBuffSize = static_cast<int>(sampFreq);
    m_sampFreq = sampFreq * 10.0;
    m_delt = 1.0 / m_sampFreq;

    if (!m_timeline->begin(t0, error))
        return false;
    m_ieph = 0;
    std::memcpy(m_eph, m_timeline->set(0).eph, sizeof(m_eph));
    m_ephShift = m_timeline->set(0).shift;
    m_haveEph = true;

    for (int i = 0; i < MAX_CHAN; i++)
        m_chan[i].prn = 0;
    for (int sv = 0; sv < MAX_SAT; sv++)
        m_allocatedSat[sv] = -1;

    m_g0 = t0;
    m_grx = incGpsTime(t0, 0.0);
    allocateChannel(xyz0);
    m_selectionDirty = true;

    // Update receiver time
    m_grx = incGpsTime(m_grx, 0.1);
    return true;
}

void GpsSimulator::setParams(const SimParams &params)
{
    m_params = params;
    m_params.fixedGain = std::clamp(m_params.fixedGain, 1, 128);
    m_params.attenuationDb = std::max(0.0, m_params.attenuationDb);
    m_attFactor = m_params.attenuationDb > 0.0 ? std::pow(10.0, -m_params.attenuationDb / 20.0) : 1.0;
    m_selectionDirty = true;
}

void GpsSimulator::allocateChannel(const double *xyzIn)
{
    double xyz[3] = {xyzIn[0], xyzIn[1], xyzIn[2]};
    int nsat = 0;
    int i, sv;
    double azel[2];

    range_t rho;
    double ref[3] = {0.0};
    double phase_ini;

    for (sv = 0; sv < MAX_SAT; sv++) {
        if (checkSatVisibility(m_eph[sv], m_grx, xyz, 0.0, azel) == 1) {
            nsat++; // Number of visible satellites

            if (m_allocatedSat[sv] == -1) // Visible but not allocated
            {
                // Allocated new satellite
                for (i = 0; i < MAX_CHAN; i++) {
                    if (m_chan[i].prn == 0) {
                        // Initialize channel
                        m_chan[i].prn = sv + 1;
                        m_chan[i].azel[0] = azel[0];
                        m_chan[i].azel[1] = azel[1];

                        // C/A code generation
                        codegen(m_chan[i].ca, m_chan[i].prn);

                        // Generate subframe
                        eph2sbf(m_eph[sv], m_ionoutc, m_chan[i].sbf);

                        // Generate navigation message
                        generateNavMsg(m_grx, &m_chan[i], 1);

                        // Initialize pseudorange
                        computeRange(&rho, m_eph[sv], &m_ionoutc, m_grx, xyz);
                        m_chan[i].rho0 = rho;

                        // Initialize carrier phase (as gps-sdr-sim)
                        computeRange(&rho, m_eph[sv], &m_ionoutc, m_grx, ref);
                        phase_ini = 0.0;
                        phase_ini -= floor(phase_ini);
                        m_chan[i].carr_phase = (unsigned int)(512.0 * 65536.0 * phase_ini);
                        break;
                    }
                }

                // Set satellite allocation channel
                if (i < MAX_CHAN)
                    m_allocatedSat[sv] = i;
            }
        } else if (m_allocatedSat[sv] >= 0) // Not visible but allocated
        {
            // Clear channel
            m_chan[m_allocatedSat[sv]].prn = 0;

            // Clear satellite allocation flag
            m_allocatedSat[sv] = -1;
        }
    }
    m_nsat = nsat;
    m_selectionDirty = true;
}

void GpsSimulator::refreshSelection()
{
    // Satellites that may contribute: allocated, not muted, above the mask.
    int order[MAX_CHAN];
    int n = 0;
    for (int i = 0; i < MAX_CHAN; ++i) {
        m_selected[i] = false;
        if (m_chan[i].prn <= 0)
            continue;
        const bool muted = (m_params.mutedPrnMask >> (m_chan[i].prn - 1)) & 1u;
        const bool belowMask = m_params.elevationMaskDeg > 0.0 && m_chan[i].azel[1] * R2D < m_params.elevationMaskDeg;
        if (muted || belowMask)
            continue;
        order[n++] = i;
    }
    if (m_params.maxSatellites > 0 && n > m_params.maxSatellites) {
        std::sort(order, order + n, [this](int a, int b) { return m_chan[a].azel[1] > m_chan[b].azel[1]; });
        n = m_params.maxSatellites;
    }
    for (int k = 0; k < n; ++k)
        m_selected[order[k]] = true;
    m_selectionDirty = false;
}

void GpsSimulator::computeEpoch(const double xyzIn[3])
{
    double xyz[3] = {xyzIn[0], xyzIn[1], xyzIn[2]};
    for (int i = 0; i < MAX_CHAN; i++) {
        if (m_chan[i].prn > 0) {
            // Refresh code phase and data bit counters
            range_t rho;
            const int sv = m_chan[i].prn - 1;

            // Current pseudorange
            computeRange(&rho, m_eph[sv], &m_ionoutc, m_grx, xyz);

            m_chan[i].azel[0] = rho.azel[0];
            m_chan[i].azel[1] = rho.azel[1];

            // Update code phase and data bit counters
            computeCodePhase(&m_chan[i], rho, 0.1);
            m_chan[i].carr_phasestep = (int)round(512.0 * 65536.0 * m_chan[i].f_carr * m_delt);

            // Path loss
            const double path_loss = 20200000.0 / rho.d;

            // Receiver antenna gain
            int ibs = (int)((90.0 - rho.azel[1] * R2D) / 5.0); // convert elevation to boresight
            ibs = std::clamp(ibs, 0, 36);
            const double ant_gain = m_antPat[ibs];

            // Signal gain
            double g = m_params.pathLoss ? path_loss * ant_gain * 128.0 : static_cast<double>(m_params.fixedGain);
            if (m_attFactor != 1.0)
                g *= m_attFactor;
            m_gain[i] = (int)g; // scaled by 2^7
            m_level[i] = 20.0 * std::log10(std::max(g, 1e-3) / 128.0);
        }
    }

    if (m_selectionDirty)
        refreshSelection();
    // Muting is applied by a zero gain: the channel keeps running so that
    // it comes back without a phase jump.
    for (int i = 0; i < MAX_CHAN; i++) {
        if (m_chan[i].prn > 0 && !m_selected[i])
            m_gain[i] = 0;
    }
}

template <typename T>
void GpsSimulator::runSamples(T *iq)
{
    channel_t *chan = m_chan;
    const double delt = m_delt;
    int iTable, ip, qp;

    for (int isamp = 0; isamp < m_iqBuffSize; isamp++) {
        int i_acc = 0;
        int q_acc = 0;

        for (int i = 0; i < MAX_CHAN; i++) {
            if (chan[i].prn > 0) {
                iTable = (chan[i].carr_phase >> 16) & 0x1ff; // 9-bit index

                ip = chan[i].dataBit * chan[i].codeCA * cosTable512[iTable] * m_gain[i];
                qp = chan[i].dataBit * chan[i].codeCA * sinTable512[iTable] * m_gain[i];

                // Accumulate for all visible satellites
                i_acc += ip;
                q_acc += qp;

                // Update code phase
                chan[i].code_phase += chan[i].f_code * delt;

                if (chan[i].code_phase >= CA_SEQ_LEN) {
                    chan[i].code_phase -= CA_SEQ_LEN;

                    chan[i].icode++;

                    if (chan[i].icode >= 20) // 20 C/A codes = 1 navigation data bit
                    {
                        chan[i].icode = 0;
                        chan[i].ibit++;

                        if (chan[i].ibit >= 30) // 30 navigation data bits = 1 word
                        {
                            chan[i].ibit = 0;
                            chan[i].iword++;
                        }

                        // Set new navigation data bit (guarded against a
                        // word index past the buffer)
                        const int w = chan[i].iword < N_DWRD ? chan[i].iword : N_DWRD - 1;
                        chan[i].dataBit = (int)((chan[i].dwrd[w] >> (29 - chan[i].ibit)) & 0x1UL) * 2 - 1;
                    }
                }

                // Set current code chip
                chan[i].codeCA = chan[i].ca[(int)chan[i].code_phase] * 2 - 1;

                // Update carrier phase
                chan[i].carr_phase += chan[i].carr_phasestep;
            }
        }

        // Scaled by 2^7
        i_acc = (i_acc + 64) >> 7;
        q_acc = (q_acc + 64) >> 7;

        if constexpr (sizeof(T) == 1) {
            // 12-bit -> 8-bit as gps-sdr-sim, saturated instead of wrapped
            iq[isamp * 2] = static_cast<int8_t>(std::clamp(i_acc >> 4, -128, 127));
            iq[isamp * 2 + 1] = static_cast<int8_t>(std::clamp(q_acc >> 4, -128, 127));
        } else {
            iq[isamp * 2] = static_cast<int16_t>(i_acc);
            iq[isamp * 2 + 1] = static_cast<int16_t>(q_acc);
        }
    }
}

void GpsSimulator::endEpoch(const double xyzIn[3])
{
    double xyz[3] = {xyzIn[0], xyzIn[1], xyzIn[2]};
    // Update navigation message and channel allocation every 30 seconds
    const int igrx = (int)(m_grx.sec * 10.0 + 0.5);

    if (igrx % 300 == 0) // Every 30 seconds
    {
        // Update navigation message
        for (int i = 0; i < MAX_CHAN; i++) {
            if (m_chan[i].prn > 0)
                generateNavMsg(m_grx, &m_chan[i], 0);
        }

        // Refresh ephemeris and subframes
        const EphemerisSet &next = m_timeline->set(m_ieph + 1);
        if (subGpsTime(next.start, m_grx) < SECONDS_IN_HOUR) {
            m_ieph++;
            const EphemerisSet &cur = m_timeline->set(m_ieph);
            std::memcpy(m_eph, cur.eph, sizeof(m_eph));
            m_ephShift = cur.shift;

            for (int i = 0; i < MAX_CHAN; i++) {
                // Generate new subframes if allocated
                if (m_chan[i].prn != 0)
                    eph2sbf(m_eph[m_chan[i].prn - 1], m_ionoutc, m_chan[i].sbf);
            }
        }

        // Update channel allocation
        allocateChannel(xyz);
    }

    // Update receiver time
    m_grx = incGpsTime(m_grx, 0.1);
}

void GpsSimulator::generateEpoch(const double xyz[3], int8_t *iq)
{
    computeEpoch(xyz);
    runSamples(iq);
    endEpoch(xyz);
}

void GpsSimulator::generateEpoch16(const double xyz[3], int16_t *iq)
{
    computeEpoch(xyz);
    runSamples(iq);
    endEpoch(xyz);
}

std::vector<SatStatus> GpsSimulator::satellites() const
{
    std::vector<SatStatus> out;
    for (int i = 0; i < MAX_CHAN; ++i) {
        const channel_t &c = m_chan[i];
        if (c.prn <= 0)
            continue;
        SatStatus s;
        s.prn = c.prn;
        s.azimuthDeg = c.azel[0] * R2D;
        if (s.azimuthDeg < 0)
            s.azimuthDeg += 360.0;
        s.elevationDeg = c.azel[1] * R2D;
        s.rangeM = c.rho0.d;
        s.dopplerHz = c.f_carr;
        s.levelDb = m_level[i];
        s.active = m_selected[i] && m_gain[i] > 0;
        s.healthy = m_haveEph && m_eph[c.prn - 1].svhlth == 0;
        out.push_back(s);
    }
    std::sort(out.begin(), out.end(), [](const SatStatus &a, const SatStatus &b) { return a.prn < b.prn; });
    return out;
}

} // namespace gnss
