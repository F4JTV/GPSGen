// Producer thread: runs the motion model and the GPS simulator epoch by
// epoch and writes 8-bit I/Q into the ring buffer read by the HackRF
// callback. Live commands (satellite selection, level, go-to, pause) are
// applied at the next epoch.
#pragma once

#include "../gnss/EphemerisStore.h"
#include "../gnss/GpsSimulator.h"
#include "../gnss/MotionModel.h"

#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

class RingBuffer;

namespace engine {

struct GeneratorConfig
{
    std::shared_ptr<const gnss::EphemerisStore> store;
    gpssim::gpstime_t startTime{}; // GPS time of the first sample
    bool route = false;
    double latDeg = 0.0, lonDeg = 0.0, altM = 0.0; // static position
    std::vector<gnss::Waypoint> waypoints;
    bool loop = false;
    gnss::SimParams params;
    double sampleRate = 2.6e6;
    double bufferSeconds = 0.5; // signal kept ahead of the transmitter
    bool ionosphere = true;
};

struct Snapshot
{
    int64_t epoch = -1;
    gpssim::gpstime_t time{}; // GPS time at the end of the epoch
    double elapsed = 0.0;
    gnss::MotionModel::State motion;
    std::vector<gnss::SatStatus> sats;
    int visible = 0;
    double ephemerisShift = 0.0;
};

class SignalGenerator
{
public:
    SignalGenerator() = default;
    ~SignalGenerator();
    SignalGenerator(const SignalGenerator &) = delete;
    SignalGenerator &operator=(const SignalGenerator &) = delete;

    bool prepare(const GeneratorConfig &config, std::string *error);
    void startThread(RingBuffer *ring);
    void stopThread();
    bool running() const { return m_running.load(); }

    // Live controls (any thread)
    void setParams(const gnss::SimParams &params);
    void goTo(double latDeg, double lonDeg, double altM, double speedKmh);
    void setPaused(bool paused);
    void setLoop(bool loop);

    // State of the given epoch, or of the closest older one still stored.
    Snapshot snapshot(int64_t epoch) const;
    Snapshot latest() const;

    int bytesPerEpoch() const { return 2 * m_sim.samplesPerEpoch(); }
    int64_t epochsGenerated() const { return m_epoch.load(); }
    double sampleRate() const { return m_sim.sampleRate(); }

    // Generates n epochs synchronously into a buffer (tests, prefill).
    void generate(int epochs, std::vector<int8_t> &out);

private:
    void run();
    void produceEpoch(int8_t *buf);
    void applyCommands();

    GeneratorConfig m_cfg;
    std::unique_ptr<gnss::EphemerisTimeline> m_timeline;
    gnss::GpsSimulator m_sim;
    gnss::MotionModel m_motion;

    RingBuffer *m_ring = nullptr;
    std::thread m_thread;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_stop{false};
    std::atomic<int64_t> m_epoch{0};

    struct GoTo
    {
        double lat, lon, alt, speed;
    };
    mutable std::mutex m_cmdMutex;
    std::optional<gnss::SimParams> m_pendingParams;
    std::optional<GoTo> m_pendingGoTo;
    std::optional<bool> m_pendingPause;
    std::optional<bool> m_pendingLoop;

    mutable std::mutex m_snapMutex;
    std::deque<Snapshot> m_snapshots;
};

} // namespace engine
