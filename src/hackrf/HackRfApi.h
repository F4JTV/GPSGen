// libhackrf loaded at run time (QLibrary), so that GPSGen starts and shows a
// clear message when the library is missing, and so that one binary works
// with the library versions shipped by the various distributions.
//
// Only the declarations needed here are reproduced; they match the ABI of
// libhackrf 2018.01 and later.
#pragma once

#include <QLibrary>
#include <QString>

#include <cstdint>

extern "C" {
struct hackrf_device;

struct hackrf_transfer
{
    hackrf_device *device;
    uint8_t *buffer;
    int buffer_length;
    int valid_length;
    void *rx_ctx;
    void *tx_ctx;
};

struct read_partid_serialno_t
{
    uint32_t part_id[2];
    uint32_t serial_no[4];
};

typedef int (*hackrf_sample_block_cb_fn)(hackrf_transfer *transfer);
}

enum HackRfStatus {
    HACKRF_SUCCESS = 0,
    HACKRF_TRUE = 1,
    HACKRF_ERROR_INVALID_PARAM = -2,
    HACKRF_ERROR_NOT_FOUND = -5,
    HACKRF_ERROR_BUSY = -6,
    HACKRF_ERROR_NO_MEM = -11,
    HACKRF_ERROR_LIBUSB = -1000,
    HACKRF_ERROR_THREAD = -1001,
    HACKRF_ERROR_STREAMING_THREAD_ERR = -1002,
    HACKRF_ERROR_STREAMING_STOPPED = -1003,
    HACKRF_ERROR_STREAMING_EXIT_CALLED = -1004,
    HACKRF_ERROR_USB_API_VERSION = -1005,
    HACKRF_ERROR_NOT_LAST_DEVICE = -2000,
    HACKRF_ERROR_OTHER = -9999,
};

class HackRfApi
{
public:
    static HackRfApi &instance();

    // Loads libhackrf and calls hackrf_init(). Safe to call repeatedly.
    bool load();
    bool isLoaded() const { return m_loaded; }
    QString errorString() const { return m_error; }
    QString libraryPath() const { return m_libraryPath; }
    QString libraryVersion() const;
    QString errorName(int code) const;

    // Opens the first HackRF (on Android: through the USB file descriptor
    // granted by the system).
    int openDevice(hackrf_device **dev, QString *detail = nullptr);

    using fn_init = int (*)();
    using fn_exit = int (*)();
    using fn_open = int (*)(hackrf_device **);
    using fn_open_by_fd = int (*)(int, hackrf_device **);
    using fn_close = int (*)(hackrf_device *);
    using fn_start_tx = int (*)(hackrf_device *, hackrf_sample_block_cb_fn, void *);
    using fn_stop_tx = int (*)(hackrf_device *);
    using fn_is_streaming = int (*)(hackrf_device *);
    using fn_set_freq = int (*)(hackrf_device *, uint64_t);
    using fn_set_sample_rate = int (*)(hackrf_device *, double);
    using fn_set_bb_bw = int (*)(hackrf_device *, uint32_t);
    using fn_compute_bb_bw = uint32_t (*)(uint32_t);
    using fn_set_gain = int (*)(hackrf_device *, uint32_t);
    using fn_set_enable = int (*)(hackrf_device *, uint8_t);
    using fn_board_id_read = int (*)(hackrf_device *, uint8_t *);
    using fn_board_id_name = const char *(*)(int);
    using fn_version_string_read = int (*)(hackrf_device *, char *, uint8_t);
    using fn_error_name = const char *(*)(int);
    using fn_library_string = const char *(*)();
    using fn_get_clkin_status = int (*)(hackrf_device *, uint8_t *);
    using fn_serialno_read = int (*)(hackrf_device *, read_partid_serialno_t *);

    fn_init init = nullptr;
    fn_exit exit = nullptr;
    fn_open open = nullptr;
    fn_open_by_fd open_by_fd = nullptr; // patched Android build only
    fn_close close = nullptr;
    fn_start_tx start_tx = nullptr;
    fn_stop_tx stop_tx = nullptr;
    fn_is_streaming is_streaming = nullptr;
    fn_set_freq set_freq = nullptr;
    fn_set_sample_rate set_sample_rate = nullptr;
    fn_set_bb_bw set_baseband_filter_bandwidth = nullptr;
    fn_compute_bb_bw compute_baseband_filter_bw = nullptr;
    fn_set_gain set_txvga_gain = nullptr;
    fn_set_enable set_amp_enable = nullptr;
    fn_set_enable set_antenna_enable = nullptr;
    fn_board_id_read board_id_read = nullptr;
    fn_board_id_name board_id_name = nullptr;
    fn_version_string_read version_string_read = nullptr;
    fn_error_name error_name = nullptr;
    fn_library_string library_version = nullptr; // optional
    fn_library_string library_release = nullptr; // optional
    fn_get_clkin_status get_clkin_status = nullptr; // optional (2023.01+)
    fn_serialno_read board_partid_serialno_read = nullptr; // optional

private:
    HackRfApi() = default;
    bool resolveAll();

    QLibrary m_lib;
    bool m_loaded = false;
    bool m_initialised = false;
    QString m_error;
    QString m_libraryPath;
};
