// QML facade: scenario settings, live controls, status and persistence.
#pragma once

#include "../engine/SignalGenerator.h"
#include "../engine/TxWorker.h"
#include "../net/EphemerisManager.h"
#include "LogModel.h"
#include "SatelliteModel.h"
#include "WaypointModel.h"

#include <QObject>
#include <QSettings>
#include <QThread>
#include <QTimer>
#include <QVariantMap>

#include <memory>

class AppController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(EphemerisManager *ephemeris READ ephemeris CONSTANT)
    Q_PROPERTY(WaypointModel *waypoints READ waypoints CONSTANT)
    Q_PROPERTY(SatelliteModel *satellites READ satellites CONSTANT)
    Q_PROPERTY(LogModel *log READ log CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(double frequencyMHz READ frequencyMHz CONSTANT)
    Q_PROPERTY(double sampleRateMsps READ sampleRateMsps CONSTANT)

    // Transmitter state
    Q_PROPERTY(int txState READ txState NOTIFY txStateChanged)
    Q_PROPERTY(bool onAir READ onAir NOTIFY txStateChanged)
    Q_PROPERTY(bool txBusy READ txBusy NOTIFY txStateChanged)

    // Scenario
    Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY scenarioChanged) // 0 fixed position, 1 route
    Q_PROPERTY(double staticLat READ staticLat NOTIFY scenarioChanged)
    Q_PROPERTY(double staticLon READ staticLon NOTIFY scenarioChanged)
    Q_PROPERTY(double staticAlt READ staticAlt WRITE setStaticAlt NOTIFY scenarioChanged)
    Q_PROPERTY(double moveSpeed READ moveSpeed WRITE setMoveSpeed NOTIFY scenarioChanged)
    Q_PROPERTY(double defaultSpeed READ defaultSpeed WRITE setDefaultSpeed NOTIFY scenarioChanged)
    Q_PROPERTY(double defaultAltitude READ defaultAltitude WRITE setDefaultAltitude NOTIFY scenarioChanged)
    Q_PROPERTY(bool routeLoop READ routeLoop WRITE setRouteLoop NOTIFY scenarioChanged)
    Q_PROPERTY(bool routePaused READ routePaused WRITE setRoutePaused NOTIFY liveChanged)
    Q_PROPERTY(bool customTime READ customTime WRITE setCustomTime NOTIFY scenarioChanged)
    Q_PROPERTY(QString customTimeText READ customTimeText WRITE setCustomTimeText NOTIFY scenarioChanged)
    Q_PROPERTY(bool customTimeValid READ customTimeValid NOTIFY scenarioChanged)

    // Signal
    Q_PROPERTY(int vgaGain READ vgaGain WRITE setVgaGain NOTIFY signalChanged)
    Q_PROPERTY(bool ampEnabled READ ampEnabled WRITE setAmpEnabled NOTIFY signalChanged)
    Q_PROPERTY(double attenuation READ attenuation WRITE setAttenuation NOTIFY signalChanged)
    Q_PROPERTY(bool pathLoss READ pathLoss WRITE setPathLoss NOTIFY signalChanged)
    Q_PROPERTY(double ppm READ ppm WRITE setPpm NOTIFY signalChanged)
    Q_PROPERTY(int maxSatellites READ maxSatellites WRITE setMaxSatellites NOTIFY signalChanged)
    Q_PROPERTY(double elevationMask READ elevationMask WRITE setElevationMask NOTIFY signalChanged)
    Q_PROPERTY(int mutedCount READ mutedCount NOTIFY signalChanged)

    // Live status
    Q_PROPERTY(bool hasSimPosition READ hasSimPosition NOTIFY liveChanged)
    Q_PROPERTY(double simLat READ simLat NOTIFY liveChanged)
    Q_PROPERTY(double simLon READ simLon NOTIFY liveChanged)
    Q_PROPERTY(double simAlt READ simAlt NOTIFY liveChanged)
    Q_PROPERTY(double simSpeed READ simSpeed NOTIFY liveChanged) // km/h
    Q_PROPERTY(double simHeading READ simHeading NOTIFY liveChanged)
    Q_PROPERTY(QString simTime READ simTime NOTIFY liveChanged)
    Q_PROPERTY(QString elapsedText READ elapsedText NOTIFY liveChanged)
    Q_PROPERTY(double routeProgress READ routeProgress NOTIFY liveChanged)
    Q_PROPERTY(bool routeFinished READ routeFinished NOTIFY liveChanged)
    Q_PROPERTY(double ephemerisShiftHours READ ephemerisShiftHours NOTIFY liveChanged)
    Q_PROPERTY(int underruns READ underruns NOTIFY liveChanged)
    Q_PROPERTY(bool hasTarget READ hasTarget NOTIFY liveChanged)
    Q_PROPERTY(double targetLat READ targetLat NOTIFY liveChanged)
    Q_PROPERTY(double targetLon READ targetLon NOTIFY liveChanged)

    // Device
    Q_PROPERTY(QVariantMap deviceInfo READ deviceInfo NOTIFY deviceChanged)
    Q_PROPERTY(QString libraryStatus READ libraryStatus NOTIFY deviceChanged)
    Q_PROPERTY(bool libraryOk READ libraryOk NOTIFY deviceChanged)

    // UI
    Q_PROPERTY(int theme READ theme WRITE setTheme NOTIFY uiChanged) // 0 system, 1 light, 2 dark
    Q_PROPERTY(double mapLat READ mapLat WRITE setMapLat NOTIFY uiChanged)
    Q_PROPERTY(double mapLon READ mapLon WRITE setMapLon NOTIFY uiChanged)
    Q_PROPERTY(double mapZoom READ mapZoom WRITE setMapZoom NOTIFY uiChanged)
    Q_PROPERTY(bool systemThemeSupported READ systemThemeSupported CONSTANT)
    Q_PROPERTY(QString tileUrl READ tileUrl CONSTANT)

public:
    explicit AppController(QObject *parent = nullptr);
    ~AppController() override;

    EphemerisManager *ephemeris() { return &m_ephemeris; }
    WaypointModel *waypoints() { return &m_waypoints; }
    SatelliteModel *satellites() { return &m_satellites; }
    LogModel *log() { return &m_log; }
    QString version() const;
    double frequencyMHz() const { return 1575.42; }
    double sampleRateMsps() const { return 2.6; }

    int txState() const { return m_txState; }
    bool onAir() const { return m_txState == engine::TxWorker::OnAir; }
    bool txBusy() const { return m_txState == engine::TxWorker::Starting || m_txState == engine::TxWorker::Stopping; }

    int mode() const { return m_mode; }
    void setMode(int mode);
    double staticLat() const { return m_staticLat; }
    double staticLon() const { return m_staticLon; }
    double staticAlt() const { return m_staticAlt; }
    void setStaticAlt(double alt);
    double moveSpeed() const { return m_moveSpeed; }
    void setMoveSpeed(double v);
    double defaultSpeed() const { return m_defaultSpeed; }
    void setDefaultSpeed(double v);
    double defaultAltitude() const { return m_defaultAlt; }
    void setDefaultAltitude(double v);
    bool routeLoop() const { return m_routeLoop; }
    void setRouteLoop(bool loop);
    bool routePaused() const { return m_routePaused; }
    void setRoutePaused(bool paused);
    bool customTime() const { return m_customTime; }
    void setCustomTime(bool on);
    QString customTimeText() const { return m_customTimeText; }
    void setCustomTimeText(const QString &text);
    bool customTimeValid() const;

    int vgaGain() const { return m_vga; }
    void setVgaGain(int gain);
    bool ampEnabled() const { return m_amp; }
    void setAmpEnabled(bool on);
    double attenuation() const { return m_params.attenuationDb; }
    void setAttenuation(double db);
    bool pathLoss() const { return m_params.pathLoss; }
    void setPathLoss(bool on);
    double ppm() const { return m_ppm; }
    void setPpm(double ppm);
    int maxSatellites() const { return m_params.maxSatellites; }
    void setMaxSatellites(int n);
    double elevationMask() const { return m_params.elevationMaskDeg; }
    void setElevationMask(double deg);
    int mutedCount() const;

    bool hasSimPosition() const { return m_hasSim; }
    double simLat() const { return m_snap.motion.latDeg; }
    double simLon() const { return m_snap.motion.lonDeg; }
    double simAlt() const { return m_snap.motion.altM; }
    double simSpeed() const { return m_snap.motion.speedMs * 3.6; }
    double simHeading() const { return m_snap.motion.headingDeg; }
    QString simTime() const { return m_simTime; }
    QString elapsedText() const;
    double routeProgress() const;
    bool routeFinished() const { return m_snap.motion.finished; }
    double ephemerisShiftHours() const { return m_snap.ephemerisShift / 3600.0; }
    int underruns() const { return m_underruns; }
    bool hasTarget() const { return m_hasTarget; }
    double targetLat() const { return m_targetLat; }
    double targetLon() const { return m_targetLon; }

    QVariantMap deviceInfo() const { return m_deviceInfo; }
    QString libraryStatus() const { return m_libraryStatus; }
    bool libraryOk() const { return m_libraryOk; }

    int theme() const { return m_theme; }
    void setTheme(int theme);
    double mapLat() const { return m_mapLat; }
    void setMapLat(double v);
    double mapLon() const { return m_mapLon; }
    void setMapLon(double v);
    double mapZoom() const { return m_mapZoom; }
    void setMapZoom(double v);
    bool systemThemeSupported() const;
    QString tileUrl() const;

    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void probeHackRf();
    Q_INVOKABLE void mapTapped(double lat, double lon);
    Q_INVOKABLE void setStaticPosition(double lat, double lon);
    Q_INVOKABLE bool isMuted(int prn) const;
    Q_INVOKABLE void setMuted(int prn, bool muted);
    Q_INVOKABLE void unmuteAll();
    Q_INVOKABLE void addLog(const QString &text, bool error) { m_log.append(text, error); }
    Q_INVOKABLE QString formatDuration(double seconds) const;

signals:
    void txStateChanged();
    void scenarioChanged();
    void signalChanged();
    void liveChanged();
    void deviceChanged();
    void uiChanged();

private:
    void loadSettings();
    void saveScenario();
    void saveSignal();
    void pushParams();
    void updateLive();
    void updatePreview();
    void onWorkerState(int state);

    EphemerisManager m_ephemeris;
    WaypointModel m_waypoints;
    SatelliteModel m_satellites;
    LogModel m_log;
    QSettings m_settings;

    QThread m_txThread;
    engine::TxWorker *m_worker = nullptr;
    std::shared_ptr<engine::SignalGenerator> m_generator;
    QTimer m_liveTimer;
    QTimer m_previewTimer;
    QTimer m_ephemerisTimer;

    int m_txState = engine::TxWorker::Idle;
    int m_mode = 0;
    double m_staticLat = 43.7102, m_staticLon = 7.2620, m_staticAlt = 20.0;
    double m_moveSpeed = 50.0;
    double m_defaultSpeed = 50.0, m_defaultAlt = 100.0;
    bool m_routeLoop = false;
    bool m_routePaused = false;
    bool m_customTime = false;
    QString m_customTimeText;

    int m_vga = 0;
    bool m_amp = false;
    double m_ppm = 0.0;
    gnss::SimParams m_params;

    engine::Snapshot m_snap;
    bool m_hasSim = false;
    QString m_simTime;
    int m_underruns = 0;
    bool m_hasTarget = false;
    double m_targetLat = 0.0, m_targetLon = 0.0;
    int m_leapSeconds = 18;

    QVariantMap m_deviceInfo;
    QString m_libraryStatus;
    bool m_libraryOk = false;

    int m_theme = 0;
    double m_mapLat = 43.7102, m_mapLon = 7.2620, m_mapZoom = 12.0;
};
