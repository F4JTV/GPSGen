// Downloads GPS broadcast ephemerides from the BKG GNSS Data Center (IGS,
// anonymous HTTPS, no account needed) and keeps them in a local cache.
//
// For a scenario day D the files of days D and D-1 are used: D gives the
// real ephemerides when it is already published, D-1 lets the simulator
// shift yesterday's sets by one day when it is not.
#pragma once

#include "../gnss/EphemerisStore.h"

#include <QDate>
#include <QDateTime>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QStringList>

#include <memory>

class QNetworkReply;

class EphemerisManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool loaded READ loaded NOTIFY changed)
    Q_PROPERTY(QString summary READ summary NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(bool statusIsError READ statusIsError NOTIFY changed)
    Q_PROPERTY(QString source READ source CONSTANT)

public:
    explicit EphemerisManager(QObject *parent = nullptr);

    bool busy() const { return m_busy; }
    bool loaded() const { return m_store != nullptr; }
    QString summary() const { return m_summary; }
    QString status() const { return m_status; }
    bool statusIsError() const { return m_statusError; }
    QString source() const;

    std::shared_ptr<const gnss::EphemerisStore> store() const { return m_store; }
    QDate loadedDay() const { return m_loadedDay; }

    // Loads the ephemerides for a scenario on 'day' (UTC). Cached files are
    // reused unless they may have been updated since; force downloads again.
    Q_INVOKABLE void refresh(bool force = false);
    void ensureForDay(const QDate &day, bool force = false);

    static QString fileNameForDay(const QDate &day);
    static QString urlForDay(const QDate &day);

signals:
    void changed();
    void storeChanged();
    void logMessage(const QString &text, bool error);

private:
    struct Job
    {
        QDate day;
        bool mandatory;
    };
    void fetchNext();
    void onReply(QNetworkReply *reply, const QDate &day);
    void parseAll();
    QString cachePath(const QDate &day) const;
    bool cacheIsFresh(const QDate &day) const;
    void setStatus(const QString &text, bool error);

    QNetworkAccessManager m_nam;
    QList<Job> m_jobs;
    QStringList m_files; // cached files to parse
    QDate m_targetDay;
    bool m_force = false;
    bool m_busy = false;
    QString m_status;
    bool m_statusError = false;
    QString m_summary;
    QDate m_loadedDay;
    std::shared_ptr<const gnss::EphemerisStore> m_store;
};
