#include "WaypointModel.h"

#include <QJsonObject>
#include <QVariantMap>

#include <algorithm>
#include <cmath>

namespace {
double haversine(const gnss::Waypoint &a, const gnss::Waypoint &b)
{
    constexpr double R = 6371008.8;
    constexpr double M_PI_ = 3.14159265358979323846;
    const double p1 = a.latDeg * M_PI_ / 180.0, p2 = b.latDeg * M_PI_ / 180.0;
    const double dp = p2 - p1, dl = (b.lonDeg - a.lonDeg) * M_PI_ / 180.0;
    const double h = std::sin(dp / 2) * std::sin(dp / 2) + std::cos(p1) * std::cos(p2) * std::sin(dl / 2) * std::sin(dl / 2);
    const double d = 2 * R * std::asin(std::min(1.0, std::sqrt(h)));
    const double dz = b.altM - a.altM;
    return std::sqrt(d * d + dz * dz);
}
} // namespace

WaypointModel::WaypointModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int WaypointModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant WaypointModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= count())
        return {};
    const gnss::Waypoint &w = m_points[index.row()];
    switch (role) {
    case LatRole:
        return w.latDeg;
    case LonRole:
        return w.lonDeg;
    case AltRole:
        return w.altM;
    case SpeedRole:
        return w.speedKmh;
    case IndexRole:
        return index.row();
    default:
        return {};
    }
}

QHash<int, QByteArray> WaypointModel::roleNames() const
{
    return {{LatRole, "lat"}, {LonRole, "lon"}, {AltRole, "alt"}, {SpeedRole, "speed"}, {IndexRole, "wpIndex"}};
}

double WaypointModel::segmentLength(int index) const
{
    if (index < 0 || index >= count())
        return 0.0;
    if (index + 1 < count())
        return haversine(m_points[index], m_points[index + 1]);
    return (m_loop && count() > 2) ? haversine(m_points[index], m_points[0]) : 0.0;
}

double WaypointModel::totalLength() const
{
    double l = 0.0;
    for (int i = 0; i < count(); ++i)
        l += segmentLength(i);
    return l;
}

double WaypointModel::totalDuration() const
{
    double t = 0.0;
    for (int i = 0; i < count(); ++i) {
        const double v = std::max(m_points[i].speedKmh, 1.0) / 3.6;
        t += segmentLength(i) / v;
    }
    return t;
}

QVariantList WaypointModel::path() const
{
    QVariantList l;
    for (const gnss::Waypoint &w : m_points)
        l << QVariantMap{{QStringLiteral("lat"), w.latDeg}, {QStringLiteral("lon"), w.lonDeg}};
    return l;
}

void WaypointModel::append(double lat, double lon, double alt, double speedKmh)
{
    beginInsertRows(QModelIndex(), count(), count());
    m_points.push_back({lat, lon, alt, speedKmh});
    endInsertRows();
    emit changed();
}

void WaypointModel::remove(int index)
{
    if (index < 0 || index >= count())
        return;
    beginRemoveRows(QModelIndex(), index, index);
    m_points.erase(m_points.begin() + index);
    endRemoveRows();
    // indices shift: refresh the index role of the following rows
    if (index < count())
        emit dataChanged(this->index(index), this->index(count() - 1), {IndexRole});
    emit changed();
}

void WaypointModel::moveTo(int index, double lat, double lon)
{
    if (index < 0 || index >= count())
        return;
    m_points[index].latDeg = lat;
    m_points[index].lonDeg = lon;
    emit dataChanged(this->index(index), this->index(index), {LatRole, LonRole});
    emit changed();
}

void WaypointModel::setAltitude(int index, double alt)
{
    if (index < 0 || index >= count())
        return;
    m_points[index].altM = alt;
    emit dataChanged(this->index(index), this->index(index), {AltRole});
    emit changed();
}

void WaypointModel::setSpeed(int index, double speedKmh)
{
    if (index < 0 || index >= count())
        return;
    m_points[index].speedKmh = std::max(1.0, speedKmh);
    emit dataChanged(this->index(index), this->index(index), {SpeedRole});
    emit changed();
}

void WaypointModel::setAllSpeeds(double speedKmh)
{
    for (auto &w : m_points)
        w.speedKmh = std::max(1.0, speedKmh);
    if (count())
        emit dataChanged(index(0), index(count() - 1), {SpeedRole});
    emit changed();
}

void WaypointModel::clear()
{
    beginResetModel();
    m_points.clear();
    endResetModel();
    emit changed();
}

void WaypointModel::reverse()
{
    beginResetModel();
    std::reverse(m_points.begin(), m_points.end());
    endResetModel();
    emit changed();
}

void WaypointModel::setLoop(bool loop)
{
    if (m_loop == loop)
        return;
    m_loop = loop;
    emit changed();
}

QJsonArray WaypointModel::toJson() const
{
    QJsonArray a;
    for (const gnss::Waypoint &w : m_points)
        a.append(QJsonObject{{QStringLiteral("lat"), w.latDeg},
                             {QStringLiteral("lon"), w.lonDeg},
                             {QStringLiteral("alt"), w.altM},
                             {QStringLiteral("speed"), w.speedKmh}});
    return a;
}

void WaypointModel::fromJson(const QJsonArray &array)
{
    beginResetModel();
    m_points.clear();
    for (const auto &v : array) {
        const QJsonObject o = v.toObject();
        gnss::Waypoint w;
        w.latDeg = o.value(QStringLiteral("lat")).toDouble();
        w.lonDeg = o.value(QStringLiteral("lon")).toDouble();
        w.altM = o.value(QStringLiteral("alt")).toDouble(100.0);
        w.speedKmh = o.value(QStringLiteral("speed")).toDouble(50.0);
        if (std::fabs(w.latDeg) <= 90.0 && std::fabs(w.lonDeg) <= 180.0)
            m_points.push_back(w);
    }
    endResetModel();
    emit changed();
}
