#pragma once

#include "../gnss/GpsSimulator.h"

#include <QAbstractListModel>

#include <vector>

class SatelliteModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int activeCount READ activeCount NOTIFY countChanged)

public:
    enum Roles {
        PrnRole = Qt::UserRole + 1,
        AzimuthRole,
        ElevationRole,
        LevelRole,
        DopplerRole,
        ActiveRole,
        MutedRole,
        HealthyRole,
        StateRole, // "active", "muted", "below mask", "limit"
        LiveRole   // true while transmitting, false for the preview
    };

    explicit SatelliteModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return static_cast<int>(m_sats.size()); }
    int activeCount() const;

    void update(const std::vector<gnss::SatStatus> &sats, const gnss::SimParams &params, bool live);

signals:
    void countChanged();

private:
    QString stateOf(const gnss::SatStatus &s) const;

    std::vector<gnss::SatStatus> m_sats;
    gnss::SimParams m_params;
    bool m_live = false;
};
