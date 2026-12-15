#include "TileNetworkFactory.h"

#include <QAtomicInt>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QNetworkRequest>
#include <QStandardPaths>

namespace {
class TileNam : public QNetworkAccessManager
{
public:
    using QNetworkAccessManager::QNetworkAccessManager;

protected:
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &original, QIODevice *data) override
    {
        QNetworkRequest req(original);
        req.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("GPSGen/" GPSGEN_VERSION " (Qt; GPS signal simulator for receiver tests)"));
        req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
        return QNetworkAccessManager::createRequest(op, req, data);
    }
};

QAtomicInt g_instance;
} // namespace

QNetworkAccessManager *TileNetworkFactory::create(QObject *parent)
{
    auto *nam = new TileNam(parent);
    nam->setTransferTimeout(20000);
    // One cache directory per manager: QNetworkDiskCache instances must not
    // share a directory (the QML engine may create several managers).
    auto *cache = new QNetworkDiskCache(nam);
    cache->setCacheDirectory(QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
                             + QStringLiteral("/tiles/%1").arg(g_instance.fetchAndAddRelaxed(1)));
    cache->setMaximumCacheSize(300LL * 1024 * 1024);
    nam->setCache(cache);
    return nam;
}
