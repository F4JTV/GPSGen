#include "AppController.h"

#include "../engine/GpsTime.h"

#ifdef Q_OS_ANDROID
#include "../android/AndroidUsb.h"
#endif

#include <QJsonArray>
#include <QJsonDocument>
#include <QTimeZone>

#include <cmath>

namespace {
const QString kTimeFormat = QStringLiteral("yyyy-MM-dd HH:mm:ss");
constexpr int kLiveIntervalMs = 200;
constexpr double M_PI_DEG = 3.14159265358979323846 / 180.0;
} // namespace

AppController::AppController(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<engine::TxSettings>();
    qRegisterMetaType<engine::GeneratorConfig>();
    qRegisterMetaType<std::shared_ptr<engine::SignalGenerator>>();

    loadSettings();

    m_worker = new engine::TxWorker;
    m_worker->moveToThread(&m_txThread);
    connect(&m_txThread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_worker, &engine::TxWorker::stateChanged, this, &AppController::onWorkerState);
    connect(m_worker, &engine::TxWorker::logMessage, this, [this](const QString &t, bool e) { m_log.append(t, e); });
    connect(m_worker, &engine::TxWorker::deviceInfo, this, [this](const QVariantMap &info) {
        m_deviceInfo = info;
        emit deviceChanged();
    });
    connect(m_worker, &engine::TxWorker::libraryStatus, this, [this](bool ok, const QString &text) {
        m_libraryOk = ok;
        m_libraryStatus = text;
        emit deviceChanged();
    });
    m_txThread.setObjectName(QStringLiteral("HackRF"));
    m_txThread.start();

    connect(&m_ephemeris, &EphemerisManager::logMessage, this, [this](const QString &t, bool e) { m_log.append(t, e); });
    connect(&m_ephemeris, &EphemerisManager::storeChanged, this, [this] {
        if (auto s = m_ephemeris.store())
            m_leapSeconds = s->leapSeconds();
        updatePreview();
    });

    connect(&m_waypoints, &WaypointModel::changed, this, [this] {
        saveScenario();
        if (m_mode == 1)
            m_previewTimer.start();
    });

    m_liveTimer.setInterval(kLiveIntervalMs);
    connect(&m_liveTimer, &QTimer::timeout, this, &AppController::updateLive);

    // Satellite preview while idle (debounced, then every 10 s)
    m_previewTimer.setSingleShot(true);
    m_previewTimer.setInterval(300);
    connect(&m_previewTimer, &QTimer::timeout, this, [this] {
        updatePreview();
        if (!onAir())
            m_previewTimer.start(10000);
    });

    // Keep the ephemerides current while the application stays open
    m_ephemerisTimer.setInterval(60 * 60 * 1000);
    connect(&m_ephemerisTimer, &QTimer::timeout, this, [this] {
        if (!onAir() && !m_customTime)
            m_ephemeris.refresh(false);
    });
    m_ephemerisTimer.start();

    m_log.append(QStringLiteral("GPSGen %1 ready").arg(version()), false);
    QTimer::singleShot(0, this, [this] { m_ephemeris.refresh(false); });
}

AppController::~AppController()
{
    if (m_worker)
        QMetaObject::invokeMethod(m_worker, &engine::TxWorker::stop, Qt::BlockingQueuedConnection);
    m_txThread.quit();
    m_txThread.wait();
}

QString AppController::version() const
{
    return QStringLiteral(GPSGEN_VERSION);
}

// ---------------------------------------------------------------------------
// Settings

void AppController::loadSettings()
{
    QSettings &s = m_settings;
    m_mode = s.value(QStringLiteral("scenario/mode"), 0).toInt();
    m_staticLat = s.value(QStringLiteral("scenario/lat"), m_staticLat).toDouble();
    m_staticLon = s.value(QStringLiteral("scenario/lon"), m_staticLon).toDouble();
    m_staticAlt = s.value(QStringLiteral("scenario/alt"), m_staticAlt).toDouble();
    m_moveSpeed = s.value(QStringLiteral("scenario/moveSpeed"), m_moveSpeed).toDouble();
    m_defaultSpeed = s.value(QStringLiteral("scenario/defaultSpeed"), m_defaultSpeed).toDouble();
    m_defaultAlt = s.value(QStringLiteral("scenario/defaultAlt"), m_defaultAlt).toDouble();
    m_routeLoop = s.value(QStringLiteral("scenario/loop"), false).toBool();
    m_customTimeText = s.value(QStringLiteral("scenario/customTime"),
                               QDateTime::currentDateTimeUtc().toString(kTimeFormat)).toString();
    m_waypoints.fromJson(QJsonDocument::fromJson(s.value(QStringLiteral("scenario/route")).toByteArray()).array());
    m_waypoints.setLoop(m_routeLoop);

    m_vga = s.value(QStringLiteral("signal/vga"), 0).toInt();
    m_ppm = s.value(QStringLiteral("signal/ppm"), 0.0).toDouble();
    m_params.attenuationDb = s.value(QStringLiteral("signal/attenuation"), 0.0).toDouble();
    m_params.pathLoss = s.value(QStringLiteral("signal/pathLoss"), true).toBool();
    // The amplifier, the satellite selection and custom time always start
    // from safe defaults.

    m_theme = s.value(QStringLiteral("ui/theme"), 0).toInt();
    m_mapLat = s.value(QStringLiteral("ui/mapLat"), m_staticLat).toDouble();
    m_mapLon = s.value(QStringLiteral("ui/mapLon"), m_staticLon).toDouble();
    m_mapZoom = s.value(QStringLiteral("ui/mapZoom"), 12.0).toDouble();
}

void AppController::saveScenario()
{
    QSettings &s = m_settings;
    s.setValue(QStringLiteral("scenario/mode"), m_mode);
    s.setValue(QStringLiteral("scenario/lat"), m_staticLat);
    s.setValue(QStringLiteral("scenario/lon"), m_staticLon);
    s.setValue(QStringLiteral("scenario/alt"), m_staticAlt);
    s.setValue(QStringLiteral("scenario/moveSpeed"), m_moveSpeed);
    s.setValue(QStringLiteral("scenario/defaultSpeed"), m_defaultSpeed);
    s.setValue(QStringLiteral("scenario/defaultAlt"), m_defaultAlt);
    s.setValue(QStringLiteral("scenario/loop"), m_routeLoop);
    s.setValue(QStringLiteral("scenario/customTime"), m_customTimeText);
    s.setValue(QStringLiteral("scenario/route"), QJsonDocument(m_waypoints.toJson()).toJson(QJsonDocument::Compact));
}

void AppController::saveSignal()
{
    QSettings &s = m_settings;
    s.setValue(QStringLiteral("signal/vga"), m_vga);
    s.setValue(QStringLiteral("signal/ppm"), m_ppm);
    s.setValue(QStringLiteral("signal/attenuation"), m_params.attenuationDb);
    s.setValue(QStringLiteral("signal/pathLoss"), m_params.pathLoss);
}

// ---------------------------------------------------------------------------
// Scenario setters

void AppController::setMode(int mode)
{
    mode = mode == 1 ? 1 : 0;
    if (mode == m_mode || onAir() || txBusy())
        return;
    m_mode = mode;
    saveScenario();
    emit scenarioChanged();
    m_previewTimer.start();
}

void AppController::setStaticPosition(double lat, double lon)
{
    if (std::fabs(lat) > 89.9 || std::fabs(lon) > 180.0)
        return;
    m_staticLat = lat;
    m_staticLon = lon;
    saveScenario();
    emit scenarioChanged();
    m_previewTimer.start();
}

void AppController::setStaticAlt(double alt)
{
    alt = qBound(-500.0, alt, 20000.0);
    if (qFuzzyCompare(alt, m_staticAlt))
        return;
    m_staticAlt = alt;
    saveScenario();
    emit scenarioChanged();
}

void AppController::setMoveSpeed(double v)
{
    m_moveSpeed = qBound(0.0, v, 2000.0);
    saveScenario();
    emit scenarioChanged();
}

void AppController::setDefaultSpeed(double v)
{
    m_defaultSpeed = qBound(1.0, v, 2000.0);
    saveScenario();
    emit scenarioChanged();
}

void AppController::setDefaultAltitude(double v)
{
    m_defaultAlt = qBound(-500.0, v, 20000.0);
    saveScenario();
    emit scenarioChanged();
}

void AppController::setRouteLoop(bool loop)
{
    if (loop == m_routeLoop)
        return;
    m_routeLoop = loop;
    m_waypoints.setLoop(loop);
    if (onAir() && m_generator && m_mode == 1)
        m_generator->setLoop(loop);
    saveScenario();
    emit scenarioChanged();
}

void AppController::setRoutePaused(bool paused)
{
    if (paused == m_routePaused)
        return;
    m_routePaused = paused;
    if (m_generator)
        m_generator->setPaused(paused);
    emit liveChanged();
}

void AppController::setCustomTime(bool on)
{
    if (on == m_customTime || onAir() || txBusy())
        return;
    m_customTime = on;
    emit scenarioChanged();
    if (on && customTimeValid()) {
        const QDate day = QDateTime::fromString(m_customTimeText, kTimeFormat).date();
        if (day != m_ephemeris.loadedDay())
            m_ephemeris.ensureForDay(day);
    } else if (!on && m_ephemeris.loadedDay() != QDateTime::currentDateTimeUtc().date()) {
        m_ephemeris.refresh(false);
    }
    m_previewTimer.start();
}

void AppController::setCustomTimeText(const QString &text)
{
    if (text == m_customTimeText)
        return;
    m_customTimeText = text.trimmed();
    saveScenario();
    emit scenarioChanged();
    if (m_customTime && customTimeValid()) {
        const QDate day = QDateTime::fromString(m_customTimeText, kTimeFormat).date();
        if (day != m_ephemeris.loadedDay())
            m_ephemeris.ensureForDay(day);
        m_previewTimer.start();
    }
}

bool AppController::customTimeValid() const
{
    QDateTime t = QDateTime::fromString(m_customTimeText, kTimeFormat);
    return t.isValid() && t.date().year() >= 2000;
}

// ---------------------------------------------------------------------------
// Signal setters (live while transmitting)

void AppController::pushParams()
{
    if (m_generator && onAir())
        m_generator->setParams(m_params);
    emit signalChanged();
    if (!onAir())
        m_previewTimer.start();
    else
        m_satellites.update(m_snap.sats, m_params, true);
}

void AppController::setVgaGain(int gain)
{
    gain = qBound(0, gain, 47);
    if (gain == m_vga)
        return;
    m_vga = gain;
    if (onAir())
        QMetaObject::invokeMethod(m_worker, [w = m_worker, gain] { w->setVgaGain(gain); }, Qt::QueuedConnection);
    saveSignal();
    emit signalChanged();
}

void AppController::setAmpEnabled(bool on)
{
    if (on == m_amp)
        return;
    m_amp = on;
    if (onAir())
        QMetaObject::invokeMethod(m_worker, [w = m_worker, on] { w->setAmpEnabled(on); }, Qt::QueuedConnection);
    emit signalChanged();
}

void AppController::setAttenuation(double db)
{
    db = qBound(0.0, std::round(db * 2.0) / 2.0, 30.0);
    if (qFuzzyCompare(db + 1.0, m_params.attenuationDb + 1.0))
        return;
    m_params.attenuationDb = db;
    saveSignal();
    pushParams();
}

void AppController::setPathLoss(bool on)
{
    if (on == m_params.pathLoss)
        return;
    m_params.pathLoss = on;
    saveSignal();
    pushParams();
}

void AppController::setPpm(double ppm)
{
    ppm = qBound(-100.0, std::round(ppm * 100.0) / 100.0, 100.0);
    if (qFuzzyCompare(ppm + 1000.0, m_ppm + 1000.0))
        return;
    m_ppm = ppm;
    saveSignal();
    emit signalChanged();
}

void AppController::setMaxSatellites(int n)
{
    n = qBound(0, n, gpssim::MAX_CHAN);
    if (n == m_params.maxSatellites)
        return;
    m_params.maxSatellites = n;
    pushParams();
}

void AppController::setElevationMask(double deg)
{
    deg = qBound(0.0, std::round(deg), 60.0);
    if (qFuzzyCompare(deg + 1.0, m_params.elevationMaskDeg + 1.0))
        return;
    m_params.elevationMaskDeg = deg;
    pushParams();
}

int AppController::mutedCount() const
{
    int n = 0;
    for (uint32_t m = m_params.mutedPrnMask; m; m &= m - 1)
        ++n;
    return n;
}

bool AppController::isMuted(int prn) const
{
    return prn >= 1 && prn <= 32 && ((m_params.mutedPrnMask >> (prn - 1)) & 1u);
}

void AppController::setMuted(int prn, bool muted)
{
    if (prn < 1 || prn > 32)
        return;
    const uint32_t bit = 1u << (prn - 1);
    const uint32_t mask = muted ? (m_params.mutedPrnMask | bit) : (m_params.mutedPrnMask & ~bit);
    if (mask == m_params.mutedPrnMask)
        return;
    m_params.mutedPrnMask = mask;
    m_log.append(QStringLiteral("PRN %1 %2").arg(prn, 2, 10, QLatin1Char('0')).arg(muted ? QStringLiteral("muted")
                                                                                          : QStringLiteral("enabled")),
                 false);
    pushParams();
}

void AppController::unmuteAll()
{
    if (!m_params.mutedPrnMask && !m_params.maxSatellites && m_params.elevationMaskDeg == 0.0)
        return;
    m_params.mutedPrnMask = 0;
    m_params.maxSatellites = 0;
    m_params.elevationMaskDeg = 0.0;
    pushParams();
}

// ---------------------------------------------------------------------------
// UI settings

void AppController::setTheme(int theme)
{
    m_theme = qBound(0, theme, 2);
    m_settings.setValue(QStringLiteral("ui/theme"), m_theme);
    emit uiChanged();
}

void AppController::setMapLat(double v)
{
    m_mapLat = v;
    m_settings.setValue(QStringLiteral("ui/mapLat"), v);
}

void AppController::setMapLon(double v)
{
    m_mapLon = v;
    m_settings.setValue(QStringLiteral("ui/mapLon"), v);
}

void AppController::setMapZoom(double v)
{
    m_mapZoom = v;
    m_settings.setValue(QStringLiteral("ui/mapZoom"), v);
}

bool AppController::systemThemeSupported() const
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    return true;
#else
    return false;
#endif
}

QString AppController::tileUrl() const
{
    // %1 = zoom, %2 = x, %3 = y. GPSGEN_TILE_URL selects another tile server.
    const QString env = qEnvironmentVariable("GPSGEN_TILE_URL");
    return env.isEmpty() ? QStringLiteral("https://tile.openstreetmap.org/%1/%2/%3.png") : env;
}

// ---------------------------------------------------------------------------
// Transmission

void AppController::start()
{
    if (onAir() || txBusy())
        return;
    auto store = m_ephemeris.store();
    if (!store) {
        m_log.append(QStringLiteral("No ephemeris loaded yet: wait for the download (or check the connection)"), true);
        if (!m_ephemeris.busy())
            m_ephemeris.refresh(false);
        return;
    }
    engine::GeneratorConfig cfg;
    cfg.store = store;
    cfg.route = (m_mode == 1);
    cfg.latDeg = m_staticLat;
    cfg.lonDeg = m_staticLon;
    cfg.altM = m_staticAlt;
    cfg.waypoints = m_waypoints.points();
    cfg.loop = m_routeLoop;
    cfg.params = m_params;
    cfg.sampleRate = sampleRateMsps() * 1e6;
    cfg.bufferSeconds = 0.5;
    if (cfg.route && cfg.waypoints.size() < 2) {
        m_log.append(QStringLiteral("Route mode: place at least two waypoints on the map"), true);
        return;
    }
    bool sync = true;
    if (m_customTime) {
        if (!customTimeValid()) {
            m_log.append(QStringLiteral("Custom start time is not valid (expected yyyy-MM-dd HH:mm:ss, UTC)"), true);
            return;
        }
        QDateTime t = QDateTime::fromString(m_customTimeText, kTimeFormat);
        t.setTimeZone(QTimeZone::utc());
        if (t.date() != m_ephemeris.loadedDay()) {
            m_log.append(QStringLiteral("Ephemerides for %1 are not loaded yet").arg(t.date().toString(Qt::ISODate)), true);
            if (!m_ephemeris.busy())
                m_ephemeris.ensureForDay(t.date());
            return;
        }
        cfg.startTime = engine::utcToGps(t, store->leapSeconds());
        sync = false;
    }

    engine::TxSettings tx;
    tx.frequencyHz = frequencyMHz() * 1e6;
    tx.sampleRate = cfg.sampleRate;
    tx.ppm = m_ppm;
    tx.vgaGain = m_vga;
    tx.ampEnabled = m_amp;

    m_routePaused = false;
    m_hasTarget = false;
    m_underruns = 0;
    m_generator = std::make_shared<engine::SignalGenerator>();
    auto gen = m_generator;
    auto *w = m_worker;
    QMetaObject::invokeMethod(
        m_worker, [w, gen, cfg, tx, sync] { w->start(gen, cfg, tx, sync); }, Qt::QueuedConnection);
}

void AppController::stop()
{
    if (m_txState == engine::TxWorker::Idle)
        return;
    QMetaObject::invokeMethod(m_worker, &engine::TxWorker::stop, Qt::QueuedConnection);
}

void AppController::probeHackRf()
{
    QMetaObject::invokeMethod(m_worker, &engine::TxWorker::probe, Qt::QueuedConnection);
}

void AppController::onWorkerState(int state)
{
    m_txState = state;
#ifdef Q_OS_ANDROID
    AndroidUsb::setKeepScreenOn(state == engine::TxWorker::OnAir);
#endif
    if (state == engine::TxWorker::OnAir) {
        m_liveTimer.start();
        m_previewTimer.stop();
    } else if (state == engine::TxWorker::Idle) {
        m_liveTimer.stop();
        m_hasTarget = false;
        if (m_hasSim && m_mode == 0) {
            // The receiver may have been moved live: keep its last position
            m_staticLat = m_snap.motion.latDeg;
            m_staticLon = m_snap.motion.lonDeg;
            saveScenario();
            emit scenarioChanged();
        }
        m_hasSim = false;
        m_generator.reset();
        m_previewTimer.start();
        emit liveChanged();
    }
    emit txStateChanged();
}

void AppController::updateLive()
{
    if (!m_generator || !onAir())
        return;
    const int bpe = m_generator->bytesPerEpoch();
    const int64_t epoch = bpe > 0 ? static_cast<int64_t>(m_worker->consumedBytes() / static_cast<uint64_t>(bpe)) - 1 : -1;
    m_snap = m_generator->snapshot(epoch);
    m_hasSim = true;
    m_simTime = engine::gpsToUtc(m_snap.time, m_leapSeconds).toString(QStringLiteral("yyyy-MM-dd HH:mm:ss 'UTC'"));
    m_underruns = static_cast<int>(m_worker->underruns());
    if (m_hasTarget && m_mode == 0 && m_snap.motion.speedMs < 0.3) {
        // Arrived: the on-air position lags the command by the buffer, so
        // test the distance rather than the motion state.
        const double dLat = (m_snap.motion.latDeg - m_targetLat) * 111320.0;
        const double dLon = (m_snap.motion.lonDeg - m_targetLon) * 111320.0 * std::cos(m_targetLat * M_PI_DEG);
        if (dLat * dLat + dLon * dLon < 4.0)
            m_hasTarget = false;
    }
    m_satellites.update(m_snap.sats, m_params, true);
    emit liveChanged();
}

void AppController::updatePreview()
{
    if (onAir() || txBusy())
        return;
    auto store = m_ephemeris.store();
    if (!store) {
        m_satellites.update({}, m_params, false);
        return;
    }
    double lat = m_staticLat, lon = m_staticLon, alt = m_staticAlt;
    if (m_mode == 1 && m_waypoints.count() > 0) {
        lat = m_waypoints.points().front().latDeg;
        lon = m_waypoints.points().front().lonDeg;
        alt = m_waypoints.points().front().altM;
    }
    gpssim::gpstime_t t = engine::utcToGps(QDateTime::currentDateTimeUtc(), store->leapSeconds());
    if (m_customTime && customTimeValid()) {
        QDateTime ct = QDateTime::fromString(m_customTimeText, kTimeFormat);
        ct.setTimeZone(QTimeZone::utc());
        t = engine::utcToGps(ct, store->leapSeconds());
    }
    const double llh[3] = {lat / gpssim::R2D, lon / gpssim::R2D, alt};
    double xyz[3];
    gpssim::llh2xyz(llh, xyz);
    gnss::EphemerisTimeline timeline(*store);
    gnss::GpsSimulator sim;
    if (!sim.start(&timeline, store->ionoutc(t), t, xyz, 2.6e6))
        return;
    sim.setParams(m_params);
    sim.evaluate(xyz);
    m_snap.ephemerisShift = sim.ephemerisShift();
    m_satellites.update(sim.satellites(), m_params, false);
    emit liveChanged();
}

void AppController::mapTapped(double lat, double lon)
{
    if (txBusy())
        return;
    if (m_mode == 0) {
        if (onAir() && m_generator) {
            m_generator->goTo(lat, lon, m_staticAlt, m_moveSpeed);
            m_hasTarget = m_moveSpeed > 0.0;
            m_targetLat = lat;
            m_targetLon = lon;
            m_staticLat = lat;
            m_staticLon = lon;
            saveScenario();
            m_log.append(m_moveSpeed > 0.0 ? QStringLiteral("Moving to %1, %2 at %3 km/h")
                                                 .arg(lat, 0, 'f', 6)
                                                 .arg(lon, 0, 'f', 6)
                                                 .arg(m_moveSpeed, 0, 'f', 0)
                                           : QStringLiteral("Jump to %1, %2").arg(lat, 0, 'f', 6).arg(lon, 0, 'f', 6),
                         false);
            emit liveChanged();
            emit scenarioChanged();
        } else {
            setStaticPosition(lat, lon);
        }
        return;
    }
    if (onAir()) {
        m_log.append(QStringLiteral("The route cannot be edited while transmitting"), true);
        return;
    }
    m_waypoints.append(lat, lon, m_defaultAlt, m_defaultSpeed);
}

QString AppController::elapsedText() const
{
    return m_hasSim ? formatDuration(std::max(0.0, m_snap.elapsed)) : QString();
}

double AppController::routeProgress() const
{
    return m_snap.motion.distanceTotal > 0 ? m_snap.motion.distanceDone / m_snap.motion.distanceTotal : 0.0;
}

QString AppController::formatDuration(double seconds) const
{
    const qint64 s = static_cast<qint64>(std::llround(seconds));
    const qint64 h = s / 3600, m = (s / 60) % 60, sec = s % 60;
    if (h > 0)
        return QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QLatin1Char('0')).arg(sec, 2, 10, QLatin1Char('0'));
    return QStringLiteral("%1:%2").arg(m).arg(sec, 2, 10, QLatin1Char('0'));
}
