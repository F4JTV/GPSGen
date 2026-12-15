#include "TxWorker.h"

#include "GpsTime.h"

#ifdef Q_OS_ANDROID
#include "../android/AndroidUsb.h"
#endif

#include <QElapsedTimer>
#include <QThread>

#include <cmath>
#include <cstring>

namespace engine {

namespace {
constexpr size_t kRingBytes = size_t(1) << 23; // 8 MiB (1.6 s at 2.6 MS/s)
constexpr double kPrefillSeconds = 0.3;

int txCallback(hackrf_transfer *t)
{
    auto *ctx = static_cast<TxContext *>(t->tx_ctx);
    const size_t want = static_cast<size_t>(t->buffer_length);
    const size_t got = ctx->ring ? ctx->ring->read(t->buffer, want) : 0;
    ctx->consumed.fetch_add(got, std::memory_order_relaxed);
    if (got < want) {
        std::memset(t->buffer + got, 0, want - got);
        ctx->underrunBytes.fetch_add(want - got, std::memory_order_relaxed);
        ctx->underruns.fetch_add(1, std::memory_order_relaxed);
    }
    t->valid_length = t->buffer_length;
    return 0;
}
} // namespace

TxWorker::TxWorker(QObject *parent)
    : QObject(parent)
{
}

TxWorker::~TxWorker()
{
    if (m_streaming && m_dev)
        HackRfApi::instance().stop_tx(m_dev);
    if (m_generator)
        m_generator->stopThread();
    closeDevice();
}

bool TxWorker::openDevice(QString &error)
{
    HackRfApi &api = HackRfApi::instance();
    if (!api.load()) {
        error = api.errorString();
        emit libraryStatus(false, error);
        return false;
    }
    emit libraryStatus(true, QStringLiteral("%1 (%2)").arg(api.libraryPath(), api.libraryVersion()));
    if (m_dev)
        return true;
    QString detail;
    const int r = api.openDevice(&m_dev, &detail);
    if (r != HACKRF_SUCCESS) {
        m_dev = nullptr;
        error = QStringLiteral("Cannot open HackRF: %1").arg(detail.isEmpty() ? api.errorName(r) : detail);
        return false;
    }
    return true;
}

void TxWorker::closeDevice()
{
    if (m_dev) {
        HackRfApi::instance().close(m_dev);
        m_dev = nullptr;
#ifdef Q_OS_ANDROID
        AndroidUsb::closeHackRf();
#endif
    }
}

void TxWorker::readInfo()
{
    HackRfApi &api = HackRfApi::instance();
    QVariantMap info;
    uint8_t board = 0xff;
    if (api.board_id_read(m_dev, &board) == HACKRF_SUCCESS)
        info.insert(QStringLiteral("board"), QString::fromLatin1(api.board_id_name(board)));
    char version[255] = {0};
    if (api.version_string_read(m_dev, version, sizeof(version) - 1) == HACKRF_SUCCESS)
        info.insert(QStringLiteral("firmware"), QString::fromLatin1(version));
    if (api.board_partid_serialno_read) {
        read_partid_serialno_t s{};
        if (api.board_partid_serialno_read(m_dev, &s) == HACKRF_SUCCESS)
            info.insert(QStringLiteral("serial"), QStringLiteral("%1%2")
                                                       .arg(s.serial_no[2], 8, 16, QLatin1Char('0'))
                                                       .arg(s.serial_no[3], 8, 16, QLatin1Char('0')));
    }
    if (api.get_clkin_status) {
        uint8_t clk = 0;
        if (api.get_clkin_status(m_dev, &clk) == HACKRF_SUCCESS)
            info.insert(QStringLiteral("clkin"), clk ? QStringLiteral("external 10 MHz reference detected")
                                                     : QStringLiteral("internal clock (no CLKIN signal)"));
    } else {
        info.insert(QStringLiteral("clkin"), QStringLiteral("unknown (libhackrf too old)"));
    }
    info.insert(QStringLiteral("library"), api.libraryVersion());
    emit deviceInfo(info);
}

bool TxWorker::configure(QString &error)
{
    HackRfApi &api = HackRfApi::instance();
    // A reference running fast by p ppm scales every frequency by (1 + p):
    // program the nominal values divided by that factor.
    const double k = 1.0 + m_settings.ppm * 1e-6;
    const double fs = m_settings.sampleRate / k;
    const auto freq = static_cast<uint64_t>(std::llround(m_settings.frequencyHz / k));
    int r = api.set_sample_rate(m_dev, fs);
    if (r == HACKRF_SUCCESS)
        r = api.set_baseband_filter_bandwidth(m_dev, api.compute_baseband_filter_bw(2500000));
    if (r == HACKRF_SUCCESS)
        r = api.set_freq(m_dev, freq);
    if (r == HACKRF_SUCCESS)
        r = api.set_txvga_gain(m_dev, static_cast<uint32_t>(qBound(0, m_settings.vgaGain, 47)));
    if (r == HACKRF_SUCCESS)
        r = api.set_amp_enable(m_dev, m_settings.ampEnabled ? 1 : 0);
    if (r == HACKRF_SUCCESS)
        r = api.set_antenna_enable(m_dev, 0); // never power the antenna port
    if (r != HACKRF_SUCCESS) {
        error = QStringLiteral("HackRF configuration failed: %1").arg(api.errorName(r));
        return false;
    }
    emit logMessage(QStringLiteral("HackRF set to %1 Hz, %2 S/s (correction %3 ppm), VGA %4 dB, amp %5")
                        .arg(freq)
                        .arg(fs, 0, 'f', 1)
                        .arg(m_settings.ppm, 0, 'f', 2)
                        .arg(m_settings.vgaGain)
                        .arg(m_settings.ampEnabled ? QStringLiteral("on") : QStringLiteral("off")),
                    false);
    return true;
}

void TxWorker::probe()
{
    if (m_state != Idle) {
        emit logMessage(QStringLiteral("HackRF busy: stop the transmission first"), true);
        return;
    }
    QString error;
    if (!openDevice(error)) {
        emit logMessage(error, true);
        return;
    }
    readInfo();
    closeDevice();
}

void TxWorker::start(std::shared_ptr<SignalGenerator> generator, GeneratorConfig config, TxSettings settings,
                     bool syncToClock)
{
    if (m_state != Idle) {
        emit logMessage(QStringLiteral("Transmitter already running"), true);
        return;
    }
    m_state = Starting;
    emit stateChanged(m_state);
    m_settings = settings;
    m_generator = std::move(generator);

    QString error;
    if (!openDevice(error) || !configure(error)) {
        endSession(error, true);
        return;
    }
    readInfo();

    // The first sample goes out right after the prefill: start the scenario
    // a little ahead of now, on the 0.1 s grid used by the simulator.
    if (syncToClock && config.store)
        config.startTime = gpsNowRounded(config.store->leapSeconds(), 0.15);
    std::string prepError;
    if (!m_generator->prepare(config, &prepError)) {
        endSession(QStringLiteral("Cannot start the simulation: %1").arg(QString::fromStdString(prepError)), true);
        return;
    }
    emit logMessage(QStringLiteral("Scenario start %1 (GPS week %2, TOW %3 s)%4")
                        .arg(gpsToUtcString(config.startTime, config.store->leapSeconds()))
                        .arg(config.startTime.week)
                        .arg(config.startTime.sec, 0, 'f', 1)
                        .arg(m_generator->snapshot(-1).ephemerisShift != 0.0
                                 ? QStringLiteral(", ephemeris shifted by %1 h")
                                       .arg(m_generator->snapshot(-1).ephemerisShift / 3600.0, 0, 'f', 1)
                                 : QString()),
                    false);

    m_ring = std::make_unique<RingBuffer>(kRingBytes);
    m_ctx.ring = m_ring.get();
    m_ctx.consumed = 0;
    m_ctx.underrunBytes = 0;
    m_ctx.underruns = 0;
    m_reportedUnderruns = 0;

    m_generator->startThread(m_ring.get());
    const size_t prefill = static_cast<size_t>(kPrefillSeconds * m_settings.sampleRate * 2.0);
    QElapsedTimer t;
    t.start();
    while (m_ring->size() < prefill && t.elapsed() < 5000)
        QThread::msleep(5);
    if (m_ring->size() < prefill) {
        endSession(QStringLiteral("Signal generation is too slow for real time on this computer"), true);
        return;
    }

    const int r = HackRfApi::instance().start_tx(m_dev, &txCallback, &m_ctx);
    if (r != HACKRF_SUCCESS) {
        endSession(QStringLiteral("hackrf_start_tx failed: %1").arg(HackRfApi::instance().errorName(r)), true);
        return;
    }
    m_streaming = true;
    m_state = OnAir;
    emit stateChanged(m_state);
    emit logMessage(QStringLiteral("On air"), false);

    if (!m_poll) {
        m_poll = new QTimer(this);
        m_poll->setInterval(500);
        connect(m_poll, &QTimer::timeout, this, &TxWorker::poll);
    }
    m_poll->start();
}

void TxWorker::poll()
{
    if (m_state != OnAir || !m_dev)
        return;
    const int r = HackRfApi::instance().is_streaming(m_dev);
    if (r != HACKRF_TRUE) {
        endSession(QStringLiteral("HackRF stopped streaming: %1").arg(HackRfApi::instance().errorName(r)), true);
        return;
    }
    const uint32_t u = m_ctx.underruns.load();
    if (u != m_reportedUnderruns) {
        emit logMessage(QStringLiteral("Buffer underrun: %1 transfer(s) padded with silence so far").arg(u), true);
        m_reportedUnderruns = u;
    }
}

void TxWorker::stop()
{
    if (m_state == Idle)
        return;
    endSession(QStringLiteral("Stopped"), false);
}

void TxWorker::endSession(const QString &reason, bool error)
{
    m_state = Stopping;
    emit stateChanged(m_state);
    if (m_poll)
        m_poll->stop();
    if (m_streaming && m_dev) {
        HackRfApi::instance().stop_tx(m_dev);
        m_streaming = false;
    }
    if (m_generator)
        m_generator->stopThread();
    closeDevice();
    m_ctx.ring = nullptr;
    m_ring.reset();
    m_generator.reset();
    emit logMessage(reason, error);
    m_state = Idle;
    emit stateChanged(m_state);
}

void TxWorker::setVgaGain(int gain)
{
    m_settings.vgaGain = qBound(0, gain, 47);
    if (m_dev && m_state == OnAir) {
        const int r = HackRfApi::instance().set_txvga_gain(m_dev, static_cast<uint32_t>(m_settings.vgaGain));
        if (r != HACKRF_SUCCESS)
            emit logMessage(QStringLiteral("TX VGA change failed: %1").arg(HackRfApi::instance().errorName(r)), true);
    }
}

void TxWorker::setAmpEnabled(bool enabled)
{
    m_settings.ampEnabled = enabled;
    if (m_dev && m_state == OnAir) {
        const int r = HackRfApi::instance().set_amp_enable(m_dev, enabled ? 1 : 0);
        if (r != HACKRF_SUCCESS)
            emit logMessage(QStringLiteral("RF amp change failed: %1").arg(HackRfApi::instance().errorName(r)), true);
        else
            emit logMessage(QStringLiteral("RF amplifier %1").arg(enabled ? QStringLiteral("on") : QStringLiteral("off")),
                            false);
    }
}

} // namespace engine
