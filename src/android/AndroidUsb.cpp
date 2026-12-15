#include "AndroidUsb.h"

#include <QCoreApplication>
#include <QtCore/qcoreapplication_platform.h>
#include <QJniEnvironment>
#include <QJniObject>

namespace {
constexpr int kNoDevice = -1;
constexpr int kPermissionPending = -2;

QJniObject appContext()
{
    return QJniObject(QNativeInterface::QAndroidApplication::context());
}
} // namespace

namespace AndroidUsb {

int openHackRf(QString *why)
{
    const QJniObject ctx = appContext();
    const jint r = QJniObject::callStaticMethod<jint>("org/gpsgen/app/UsbHelper", "open",
                                                      "(Landroid/content/Context;)I", ctx.object());
    QJniEnvironment env;
    if (env.checkAndClearExceptions()) {
        if (why)
            *why = QStringLiteral("Android USB access failed (Java exception)");
        return -1;
    }
    if (r >= 0)
        return r;
    if (why) {
        if (r == kNoDevice)
            *why = QStringLiteral("no HackRF connected (USB OTG adapter?)");
        else if (r == kPermissionPending)
            *why = QStringLiteral("USB permission requested: accept the dialog, then start again");
        else
            *why = QStringLiteral("the HackRF could not be opened");
    }
    return -1;
}

void closeHackRf()
{
    QJniObject::callStaticMethod<void>("org/gpsgen/app/UsbHelper", "closeConnection", "()V");
    QJniEnvironment env;
    env.checkAndClearExceptions();
}

void setKeepScreenOn(bool on)
{
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([on] {
        QJniObject activity(QNativeInterface::QAndroidApplication::context());
        QJniObject window = activity.callObjectMethod("getWindow", "()Landroid/view/Window;");
        if (window.isValid()) {
            constexpr jint FLAG_KEEP_SCREEN_ON = 0x00000080;
            if (on)
                window.callMethod<void>("addFlags", "(I)V", FLAG_KEEP_SCREEN_ON);
            else
                window.callMethod<void>("clearFlags", "(I)V", FLAG_KEEP_SCREEN_ON);
        }
        QJniEnvironment env;
        env.checkAndClearExceptions();
    });
}

} // namespace AndroidUsb
