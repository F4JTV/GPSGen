#include "SignalGenerator.h"

#include "../hackrf/RingBuffer.h"

#include <chrono>

namespace engine {

namespace {
constexpr size_t kMaxSnapshots = 120; // 12 s of history at 10 epochs/s
}

SignalGenerator::~SignalGenerator()
{
    stopThread();
}

bool SignalGenerator::prepare(const GeneratorConfig &config, std::string *error)
{
    stopThread();
    m_cfg = config;
    if (!m_cfg.store || m_cfg.store->isEmpty()) {
        if (error)
            *error = "no ephemeris loaded";
        return false;
    }
    if (m_cfg.route) {
        if (!m_motion.setRoute(m_cfg.waypoints, m_cfg.loop)) {
            if (error)
                *error = "the route needs at least two distinct waypoints";
            return false;
        }
    } else {
        m_motion.setStatic(m_cfg.latDeg, m_cfg.lonDeg, m_cfg.altM);
    }

    double xyz0[3];
    m_motion.position(xyz0);
    m_timeline = std::make_unique<gnss::EphemerisTimeline>(*m_cfg.store);
    if (!m_sim.start(m_timeline.get(), m_cfg.store->ionoutc(m_cfg.startTime, m_cfg.ionosphere), m_cfg.startTime, xyz0,
                     m_cfg.sampleRate, error))
        return false;
    m_sim.setParams(m_cfg.params);

    m_epoch = 0;
    {
        std::lock_guard<std::mutex> lock(m_cmdMutex);
        m_pendingParams.reset();
        m_pendingGoTo.reset();
        m_pendingPause.reset();
        m_pendingLoop.reset();
    }
    {
        std::lock_guard<std::mutex> lock(m_snapMutex);
        m_snapshots.clear();
        Snapshot s;
        s.epoch = -1;
        s.time = m_sim.startTime();
        s.motion = m_motion.state();
        s.sats = m_sim.satellites();
        s.visible = m_sim.visibleCount();
        s.ephemerisShift = m_sim.ephemerisShift();
        m_snapshots.push_back(s);
    }
    return true;
}

void SignalGenerator::applyCommands()
{
    std::lock_guard<std::mutex> lock(m_cmdMutex);
    if (m_pendingParams) {
        m_sim.setParams(*m_pendingParams);
        m_pendingParams.reset();
    }
    if (m_pendingLoop) {
        m_motion.setLoop(*m_pendingLoop);
        m_pendingLoop.reset();
    }
    if (m_pendingPause) {
        m_motion.setPaused(*m_pendingPause);
        m_pendingPause.reset();
    }
    if (m_pendingGoTo) {
        m_motion.goTo(m_pendingGoTo->lat, m_pendingGoTo->lon, m_pendingGoTo->alt, m_pendingGoTo->speed);
        m_pendingGoTo.reset();
    }
}

void SignalGenerator::produceEpoch(int8_t *buf)
{
    applyCommands();
    double xyz[3];
    m_motion.step(gnss::GpsSimulator::kEpoch, xyz);
    m_sim.generateEpoch(xyz, buf);

    Snapshot s;
    s.epoch = m_epoch.load();
    s.time = gpssim::incGpsTime(m_sim.time(), -gnss::GpsSimulator::kEpoch);
    s.elapsed = m_sim.elapsed();
    s.motion = m_motion.state();
    s.sats = m_sim.satellites();
    s.visible = m_sim.visibleCount();
    s.ephemerisShift = m_sim.ephemerisShift();
    {
        std::lock_guard<std::mutex> lock(m_snapMutex);
        m_snapshots.push_back(std::move(s));
        while (m_snapshots.size() > kMaxSnapshots)
            m_snapshots.pop_front();
    }
    ++m_epoch;
}

void SignalGenerator::run()
{
    std::vector<int8_t> buf(bytesPerEpoch());
    const size_t target = static_cast<size_t>(m_cfg.bufferSeconds * m_sim.sampleRate() * 2.0);
    const size_t limit = std::max(target, buf.size());
    while (!m_stop.load()) {
        if (m_ring->size() + buf.size() > limit || m_ring->freeSpace() < buf.size()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }
        produceEpoch(buf.data());
        m_ring->write(buf.data(), buf.size());
    }
    m_running = false;
}

void SignalGenerator::startThread(RingBuffer *ring)
{
    stopThread();
    m_ring = ring;
    m_stop = false;
    m_running = true;
    m_thread = std::thread([this] { run(); });
}

void SignalGenerator::stopThread()
{
    m_stop = true;
    if (m_thread.joinable())
        m_thread.join();
    m_running = false;
}

void SignalGenerator::generate(int epochs, std::vector<int8_t> &out)
{
    out.resize(static_cast<size_t>(epochs) * bytesPerEpoch());
    for (int i = 0; i < epochs; ++i)
        produceEpoch(out.data() + static_cast<size_t>(i) * bytesPerEpoch());
}

void SignalGenerator::setParams(const gnss::SimParams &params)
{
    std::lock_guard<std::mutex> lock(m_cmdMutex);
    m_pendingParams = params;
}

void SignalGenerator::goTo(double latDeg, double lonDeg, double altM, double speedKmh)
{
    std::lock_guard<std::mutex> lock(m_cmdMutex);
    m_pendingGoTo = GoTo{latDeg, lonDeg, altM, speedKmh};
}

void SignalGenerator::setPaused(bool paused)
{
    std::lock_guard<std::mutex> lock(m_cmdMutex);
    m_pendingPause = paused;
}

void SignalGenerator::setLoop(bool loop)
{
    std::lock_guard<std::mutex> lock(m_cmdMutex);
    m_pendingLoop = loop;
}

Snapshot SignalGenerator::snapshot(int64_t epoch) const
{
    std::lock_guard<std::mutex> lock(m_snapMutex);
    if (m_snapshots.empty())
        return {};
    for (auto it = m_snapshots.rbegin(); it != m_snapshots.rend(); ++it) {
        if (it->epoch <= epoch)
            return *it;
    }
    return m_snapshots.front();
}

Snapshot SignalGenerator::latest() const
{
    std::lock_guard<std::mutex> lock(m_snapMutex);
    return m_snapshots.empty() ? Snapshot{} : m_snapshots.back();
}

} // namespace engine
