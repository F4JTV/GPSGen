// Network access for QML (map tiles): identifies the application as the
// OpenStreetMap tile usage policy requires, and keeps a disk cache so that
// tiles already seen remain available without a connection.
#pragma once

#include <QQmlNetworkAccessManagerFactory>

class TileNetworkFactory : public QQmlNetworkAccessManagerFactory
{
public:
    QNetworkAccessManager *create(QObject *parent) override;
};
