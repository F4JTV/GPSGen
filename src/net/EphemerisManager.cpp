#include "EphemerisManager.h"

#include "../engine/GpsTime.h"
#include "../gnss/Gzip.h"
#include "../gnss/RinexNav.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimeZone>

#include <thread>

namespace {
// BKG publishes BRDC00WRD_S (RINEX 3 mixed, generated from the IGS real-time
// streams) for every day. Overridable for tests with GPSGEN_EPHEMERIS_URL.
const char *kDefaultBase = "https://igs.bkg.bund.de/root_ftp/IGS/BRDC";

QString baseUrl()
{
    const QString env = qEnvironmentVariable("GPSGEN_EPHEMERIS_URL");
    return env.isEmpty() ? QString::fromLatin1(kDefaultBase) : env;
}

QString ymdDoy(const QDate &day)
{
    return QStringLiteral("%1%2").arg(day.year()).arg(day.dayOfYear(), 3, 10, QLatin1Char('0'));
}
} // namespace

EphemerisManager::EphemerisManager(QObject *parent)
    : QObject(parent)
{
    m_nam.setTransferTimeout(30000);
    m_nam.setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
}

QString EphemerisManager::source() const
{
    return QStringLiteral("BKG GNSS Data Center (IGS), BRDC00WRD_S");
}

QString EphemerisManager::fileNameForDay(const QDate &day)
{
    // (no "%10000" placeholder: QString::arg() would read it as %10)
    return QStringLiteral("BRDC00WRD_S_") + ymdDoy(day) + QStringLiteral("0000_01D_MN.rnx");
}

QString EphemerisManager::urlForDay(const QDate &day)
{
    return QStringLiteral("%1/%2/%3/%4.gz")
        .arg(baseUrl())
        .arg(day.year())
        .arg(day.dayOfYear(), 3, 10, QLatin1Char('0'))
        .arg(fileNameForDay(day));
}

QString EphemerisManager::cachePath(const QDate &day) const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/ephemeris");
    QDir().mkpath(dir);
    return dir + QLatin1Char('/') + fileNameForDay(day);
}

bool EphemerisManager::cacheIsFresh(const QDate &day) const
{
    const QFileInfo fi(cachePath(day));
    if (!fi.exists() || fi.size() == 0)
        return false;
    const QDateTime mtime = fi.lastModified().toUTC();
    const QDateTime dayEnd(day.addDays(1), QTime(0, 0), QTimeZone::utc());
    // A day's file is final once it was fetched well after that day ended;
    // the current day's file grows, so refresh it after an hour.
    if (mtime > dayEnd.addSecs(3 * 3600))
        return true;
    return mtime.secsTo(QDateTime::currentDateTimeUtc()) < 3600;
}

void EphemerisManager::setStatus(const QString &text, bool error)
{
    m_status = text;
    m_statusError = error;
    emit changed();
    emit logMessage(text, error);
}

void EphemerisManager::refresh(bool force)
{
    ensureForDay(QDateTime::currentDateTimeUtc().date(), force);
}

void EphemerisManager::ensureForDay(const QDate &day, bool force)
{
    if (m_busy)
        return;
    m_targetDay = day;
    m_force = force;
    m_jobs = {{day, false}, {day.addDays(-1), false}, {day.addDays(-2), false}};
    m_files.clear();
    m_busy = true;
    setStatus(QStringLiteral("Updating ephemerides…"), false);
    fetchNext();
}

void EphemerisManager::fetchNext()
{
    // Two days are enough (D, D-1); D-2 only when one of them is missing.
    if (m_jobs.isEmpty() || m_files.size() >= 2) {
        parseAll();
        return;
    }
    const Job job = m_jobs.takeFirst();
    const QDate today = QDateTime::currentDateTimeUtc().date();
    if (job.day > today) { // nothing published for the future
        fetchNext();
        return;
    }
    if (!m_force && cacheIsFresh(job.day)) {
        m_files << cachePath(job.day);
        fetchNext();
        return;
    }
    QNetworkRequest req{QUrl(urlForDay(job.day))};
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("GPSGen/" GPSGEN_VERSION));
    QNetworkReply *reply = m_nam.get(req);
    const QDate day = job.day;
    connect(reply, &QNetworkReply::finished, this, [this, reply, day] { onReply(reply, day); });
}

void EphemerisManager::onReply(QNetworkReply *reply, const QDate &day)
{
    reply->deleteLater();
    const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray data = reply->readAll();
    const QString path = cachePath(day);
    if (reply->error() == QNetworkReply::NoError && http == 200) {
        std::string raw, err;
        const std::string gz(data.constData(), static_cast<size_t>(data.size()));
        if (gnss::gunzip(gz, raw, &err)) {
            QSaveFile f(path);
            if (f.open(QIODevice::WriteOnly) && f.write(raw.data(), static_cast<qint64>(raw.size())) == qint64(raw.size())
                && f.commit()) {
                emit logMessage(QStringLiteral("Downloaded %1 (%2 kB)").arg(fileNameForDay(day)).arg(data.size() / 1024),
                                false);
                m_files << path;
            } else {
                emit logMessage(QStringLiteral("Cannot write %1").arg(path), true);
            }
        } else {
            emit logMessage(QStringLiteral("%1: %2").arg(fileNameForDay(day), QString::fromStdString(err)), true);
        }
    } else {
        const QString why = http == 404 ? QStringLiteral("not published yet")
                                        : (http ? QStringLiteral("HTTP %1").arg(http) : reply->errorString());
        emit logMessage(QStringLiteral("%1: %2").arg(fileNameForDay(day), why), http != 404);
        if (QFileInfo::exists(path)) {
            emit logMessage(QStringLiteral("Using the cached copy of %1").arg(fileNameForDay(day)), false);
            m_files << path;
        }
    }
    fetchNext();
}

void EphemerisManager::parseAll()
{
    if (m_files.isEmpty()) {
        m_busy = false;
        setStatus(m_store ? QStringLiteral("Update failed, keeping the ephemerides already loaded")
                          : QStringLiteral("No ephemeris available: check the Internet connection"),
                  true);
        return;
    }
    const QStringList files = m_files;
    const QDate target = m_targetDay;
    QPointer<EphemerisManager> self(this);
    std::thread([self, files, target] {
        auto store = std::make_shared<gnss::EphemerisStore>();
        QStringList problems;
        int records = 0;
        for (const QString &path : files) {
            QFile f(path);
            if (!f.open(QIODevice::ReadOnly)) {
                problems << QStringLiteral("cannot read %1").arg(path);
                continue;
            }
            const QByteArray bytes = f.readAll();
            gnss::NavData nav;
            std::string err;
            if (!gnss::parseRinexNav(std::string(bytes.constData(), static_cast<size_t>(bytes.size())), nav, &err)) {
                problems << QStringLiteral("%1: %2").arg(QFileInfo(path).fileName(), QString::fromStdString(err));
                continue;
            }
            records += static_cast<int>(nav.ephemerides.size());
            store->add(nav);
        }
        store->finalize();
        QCoreApplication *app = QCoreApplication::instance();
        if (!app || QCoreApplication::closingDown())
            return;
        QMetaObject::invokeMethod(
            app,
            [self, store, problems, records, target] {
                if (!self)
                    return;
                self->m_busy = false;
                for (const QString &p : problems)
                    emit self->logMessage(p, true);
                if (store->isEmpty()) {
                    self->setStatus(QStringLiteral("No usable GPS ephemeris in the downloaded files"), true);
                    return;
                }
                self->m_store = store;
                self->m_loadedDay = target;
                const int leap = store->leapSeconds();
                // Days covered (GPS calendar, i.e. the days of the files)
                QStringList days;
                for (const gnss::EphemerisSet &set : store->realSets()) {
                    gpssim::datetime_t d;
                    gpssim::gps2date(&set.start, &d);
                    const QString label = QDate(d.y, d.m, d.d).toString(QStringLiteral("dd/MM"));
                    if (!days.contains(label))
                        days << label;
                }
                while (days.size() > 3)
                    days.removeLast();
                const gpssim::gpstime_t now = engine::utcToGps(QDateTime::currentDateTimeUtc(), leap);
                const bool current = store->hasRealSetNear(now);
                self->m_summary = QStringLiteral("%1 GPS satellites, data of %2%3")
                                      .arg(store->satelliteCount())
                                      .arg(days.join(QStringLiteral(", ")))
                                      .arg(current || target != QDateTime::currentDateTimeUtc().date()
                                               ? QString()
                                               : QStringLiteral(" (shifted to today)"));
                self->setStatus(QStringLiteral("Ephemerides ready (%1 records)").arg(records), false);
                emit self->storeChanged();
            },
            Qt::QueuedConnection);
    }).detach();
}
