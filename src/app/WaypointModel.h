#pragma once

#include "../gnss/MotionModel.h"

#include <QAbstractListModel>
#include <QJsonArray>
#include <QVariantList>

#include <vector>

class WaypointModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(double totalLength READ totalLength NOTIFY changed)   // metres
    Q_PROPERTY(double totalDuration READ totalDuration NOTIFY changed) // seconds
    Q_PROPERTY(QVariantList path READ path NOTIFY changed)            // [{lat, lon}, ...]

public:
    enum Roles { LatRole = Qt::UserRole + 1, LonRole, AltRole, SpeedRole, IndexRole };

    explicit WaypointModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return static_cast<int>(m_points.size()); }
    double totalLength() const;
    double totalDuration() const;
    QVariantList path() const;

    Q_INVOKABLE void append(double lat, double lon, double alt, double speedKmh);
    Q_INVOKABLE void remove(int index);
    Q_INVOKABLE void moveTo(int index, double lat, double lon);
    Q_INVOKABLE void setAltitude(int index, double alt);
    Q_INVOKABLE void setSpeed(int index, double speedKmh);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void reverse();
    Q_INVOKABLE void setAllSpeeds(double speedKmh);
    Q_INVOKABLE double segmentLength(int index) const;

    void setLoop(bool loop);
    const std::vector<gnss::Waypoint> &points() const { return m_points; }
    QJsonArray toJson() const;
    void fromJson(const QJsonArray &array);

signals:
    void changed();

private:
    std::vector<gnss::Waypoint> m_points;
    bool m_loop = false;
};
