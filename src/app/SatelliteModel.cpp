#include "SatelliteModel.h"

SatelliteModel::SatelliteModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int SatelliteModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

int SatelliteModel::activeCount() const
{
    int n = 0;
    for (const auto &s : m_sats)
        n += s.active ? 1 : 0;
    return n;
}

QString SatelliteModel::stateOf(const gnss::SatStatus &s) const
{
    if ((m_params.mutedPrnMask >> (s.prn - 1)) & 1u)
        return QStringLiteral("muted");
    if (m_params.elevationMaskDeg > 0.0 && s.elevationDeg < m_params.elevationMaskDeg)
        return QStringLiteral("below mask");
    if (!s.active)
        return QStringLiteral("limit");
    return QStringLiteral("active");
}

QVariant SatelliteModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= count())
        return {};
    const gnss::SatStatus &s = m_sats[index.row()];
    switch (role) {
    case PrnRole:
        return s.prn;
    case AzimuthRole:
        return s.azimuthDeg;
    case ElevationRole:
        return s.elevationDeg;
    case LevelRole:
        return s.levelDb;
    case DopplerRole:
        return s.dopplerHz;
    case ActiveRole:
        return s.active;
    case MutedRole:
        return bool((m_params.mutedPrnMask >> (s.prn - 1)) & 1u);
    case HealthyRole:
        return s.healthy;
    case StateRole:
        return stateOf(s);
    case LiveRole:
        return m_live;
    default:
        return {};
    }
}

QHash<int, QByteArray> SatelliteModel::roleNames() const
{
    return {{PrnRole, "prn"},           {AzimuthRole, "azimuth"}, {ElevationRole, "elevation"},
            {LevelRole, "level"},       {DopplerRole, "doppler"}, {ActiveRole, "active"},
            {MutedRole, "muted"},       {HealthyRole, "healthy"}, {StateRole, "satState"},
            {LiveRole, "live"}};
}

void SatelliteModel::update(const std::vector<gnss::SatStatus> &sats, const gnss::SimParams &params, bool live)
{
    bool samePrns = sats.size() == m_sats.size();
    for (size_t i = 0; samePrns && i < sats.size(); ++i)
        samePrns = sats[i].prn == m_sats[i].prn;
    m_params = params;
    m_live = live;
    if (samePrns) {
        m_sats = sats;
        if (!m_sats.empty())
            emit dataChanged(index(0), index(count() - 1));
    } else {
        beginResetModel();
        m_sats = sats;
        endResetModel();
    }
    emit countChanged();
}
