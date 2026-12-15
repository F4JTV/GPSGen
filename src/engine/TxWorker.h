// HackRF control, running in its own thread (blocking USB calls stay off the
// GUI thread). Streams the ring buffer filled by SignalGenerator.
#pragma once

#include "../hackrf/HackRfApi.h"
#include "../hackrf/RingBuffer.h"
#include "SignalGenerator.h"

#include <QObject>
#include <QTimer>
#include <QVariantMap>

#include <atomic>
#include <memory>

namespace engine {

struct TxSettings
{
    double frequencyHz = 1575.42e6;
    double sampleRate = 2.6e6;
    double ppm = 0.0;     // HackRF reference error, corrected on frequency and sample rate
    int vgaGain = 0;      // 0..47 dB
    bool ampEnabled = false;
};

struct TxContext
{
    RingBuffer *ring = nullptr;
    std::atomic<uint64_t> consumed{0};
    std::atomic<uint64_t> underrunBytes{0};
    std::atomic<uint32_t> underruns{0};
};

class TxWorker : public QObject
{
    Q_OBJECT
public:
    enum State { Idle = 0, Starting, OnAir, Stopping };
    Q_ENUM(State)

    explicit TxWorker(QObject *parent = nullptr);
    ~TxWorker() override;

    // Read from the GUI thread for the status display.
    uint64_t consumedBytes() const { return m_ctx.consumed.load(); }
    uint32_t underruns() const { return m_ctx.underruns.load(); }

public slots:
    void probe();
    // Prepares the generator and starts streaming. With syncToClock the
    // scenario starts at the current UTC time (converted to GPS time).
    void start(std::shared_ptr<engine::SignalGenerator> generator, engine::GeneratorConfig config,
               engine::TxSettings settings, bool syncToClock);
    void stop();
    void setVgaGain(int gain);
    void setAmpEnabled(bool enabled);

signals:
    void stateChanged(int state);
    void deviceInfo(const QVariantMap &info);
    void logMessage(const QString &text, bool error);
    void libraryStatus(bool loaded, const QString &text);

private:
    bool openDevice(QString &error);
    void closeDevice();
    bool configure(QString &error);
    void readInfo();
    void endSession(const QString &reason, bool error);
    void poll();

    hackrf_device *m_dev = nullptr;
    QTimer *m_poll = nullptr;
    std::shared_ptr<SignalGenerator> m_generator;
    std::unique_ptr<RingBuffer> m_ring;
    TxContext m_ctx;
    TxSettings m_settings;
    State m_state = Idle;
    bool m_streaming = false;
    uint32_t m_reportedUnderruns = 0;
};

} // namespace engine

Q_DECLARE_METATYPE(engine::TxSettings)
Q_DECLARE_METATYPE(engine::GeneratorConfig)
Q_DECLARE_METATYPE(std::shared_ptr<engine::SignalGenerator>)
