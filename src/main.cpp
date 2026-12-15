#include "app/AppController.h"
#include "app/TileNetworkFactory.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

namespace {
QtMessageHandler g_defaultHandler = nullptr;

// Map tiles that cannot be fetched (no connection) are expected in the
// field: keep them out of the console.
void messageFilter(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
    if (type == QtWarningMsg && msg.contains(QLatin1String("QQuickImage")))
        return;
    if (g_defaultHandler)
        g_defaultHandler(type, context, msg);
}
} // namespace

int main(int argc, char *argv[])
{
    g_defaultHandler = qInstallMessageHandler(messageFilter);
    QGuiApplication::setOrganizationName(QStringLiteral("GPSGen"));
    QGuiApplication::setApplicationName(QStringLiteral("GPSGen"));
    QGuiApplication::setApplicationVersion(QStringLiteral(GPSGEN_VERSION));
    QGuiApplication app(argc, argv);
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/gpsgen-256.png")));
    QQuickStyle::setStyle(QStringLiteral("Material"));

    AppController controller;

    QQmlApplicationEngine engine;
    TileNetworkFactory networkFactory;
    engine.setNetworkAccessManagerFactory(&networkFactory);
    engine.rootContext()->setContextProperty(QStringLiteral("App"), &controller);
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
        Qt::QueuedConnection);
    engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/GPSGenUi/Main.qml")));
    return app.exec();
}
