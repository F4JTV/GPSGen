#include "HackRfApi.h"

#include <QCoreApplication>
#include <QDir>
#include <QStringList>

#include <type_traits>

#ifdef Q_OS_ANDROID
#include "../android/AndroidUsb.h"
#endif

HackRfApi &HackRfApi::instance()
{
    static HackRfApi api;
    return api;
}

namespace {
QStringList candidateLibraries()
{
    QStringList names;
#if defined(Q_OS_WIN)
    names << QStringLiteral("hackrf.dll") << QStringLiteral("libhackrf.dll");
#elif defined(Q_OS_MACOS)
    names << QStringLiteral("libhackrf.0.dylib") << QStringLiteral("libhackrf.dylib");
#elif defined(Q_OS_ANDROID)
    names << QStringLiteral("libhackrf.so");
#else
    names << QStringLiteral("libhackrf.so.0") << QStringLiteral("libhackrf.so");
#endif
    QStringList paths;
    // 0. Explicit override (tests, custom builds)
    const QString env = qEnvironmentVariable("GPSGEN_LIBHACKRF");
    if (!env.isEmpty())
        paths << env;
#if !defined(Q_OS_ANDROID)
    // 1. Next to the executable (Windows installer, portable builds, AppImage)
    const QString appDir = QCoreApplication::applicationDirPath();
    for (const QString &n : names)
        paths << QDir(appDir).filePath(n);
#endif
#if defined(Q_OS_MACOS)
    for (const QString &n : names) {
        paths << QStringLiteral("/opt/homebrew/lib/") + n;
        paths << QStringLiteral("/usr/local/lib/") + n;
    }
#endif
    // 2. System search path
    paths << names;
    return paths;
}
} // namespace

bool HackRfApi::load()
{
    if (m_loaded)
        return true;

    QStringList tried;
    for (const QString &candidate : candidateLibraries()) {
        m_lib.setFileName(candidate);
        if (m_lib.load()) {
            m_libraryPath = m_lib.fileName();
            break;
        }
        tried << candidate;
    }
    if (!m_lib.isLoaded()) {
        m_error = QStringLiteral("libhackrf not found (tried: %1)").arg(tried.join(QStringLiteral(", ")));
        return false;
    }
    if (!resolveAll()) {
        m_lib.unload();
        return false;
    }
    const int r = init();
    if (r != HACKRF_SUCCESS) {
        m_error = QStringLiteral("hackrf_init() failed: %1").arg(errorName(r));
        m_lib.unload();
        return false;
    }
    m_initialised = true;
    m_loaded = true;
    m_error.clear();
    return true;
}

bool HackRfApi::resolveAll()
{
    QStringList missing;
    auto get = [&](auto &fn, const char *symbol, bool required = true) {
        fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(m_lib.resolve(symbol));
        if (!fn && required)
            missing << QString::fromLatin1(symbol);
    };
    get(init, "hackrf_init");
    get(exit, "hackrf_exit");
    get(open, "hackrf_open");
    get(open_by_fd, "hackrf_open_by_fd", false);
    get(close, "hackrf_close");
    get(start_tx, "hackrf_start_tx");
    get(stop_tx, "hackrf_stop_tx");
    get(is_streaming, "hackrf_is_streaming");
    get(set_freq, "hackrf_set_freq");
    get(set_sample_rate, "hackrf_set_sample_rate");
    get(set_baseband_filter_bandwidth, "hackrf_set_baseband_filter_bandwidth");
    get(compute_baseband_filter_bw, "hackrf_compute_baseband_filter_bw");
    get(set_txvga_gain, "hackrf_set_txvga_gain");
    get(set_amp_enable, "hackrf_set_amp_enable");
    get(set_antenna_enable, "hackrf_set_antenna_enable");
    get(board_id_read, "hackrf_board_id_read");
    get(board_id_name, "hackrf_board_id_name");
    get(version_string_read, "hackrf_version_string_read");
    get(error_name, "hackrf_error_name");
    get(library_version, "hackrf_library_version", false);
    get(library_release, "hackrf_library_release", false);
    get(get_clkin_status, "hackrf_get_clkin_status", false);
    get(board_partid_serialno_read, "hackrf_board_partid_serialno_read", false);

    if (!missing.isEmpty()) {
        m_error = QStringLiteral("libhackrf at %1 is missing symbols: %2")
                      .arg(m_lib.fileName(), missing.join(QStringLiteral(", ")));
        return false;
    }
    return true;
}

QString HackRfApi::libraryVersion() const
{
    if (!m_loaded)
        return {};
    QString v;
    if (library_release)
        v = QString::fromLatin1(library_release());
    if (library_version)
        v += (v.isEmpty() ? QString() : QStringLiteral(" / ")) + QString::fromLatin1(library_version());
    return v.isEmpty() ? QStringLiteral("unknown") : v;
}

QString HackRfApi::errorName(int code) const
{
    if (error_name) {
        const char *n = error_name(code);
        if (n)
            return QStringLiteral("%1 (%2)").arg(QString::fromLatin1(n)).arg(code);
    }
    return QStringLiteral("error %1").arg(code);
}

int HackRfApi::openDevice(hackrf_device **dev, QString *detail)
{
#ifdef Q_OS_ANDROID
    if (!open_by_fd) {
        if (detail)
            *detail = QStringLiteral("this libhackrf build cannot open a device from an Android USB handle");
        return HACKRF_ERROR_OTHER;
    }
    QString why;
    const int fd = AndroidUsb::openHackRf(&why);
    if (fd < 0) {
        if (detail)
            *detail = why;
        return HACKRF_ERROR_NOT_FOUND;
    }
    return open_by_fd(fd, dev);
#else
    Q_UNUSED(detail);
    return open(dev);
#endif
}
