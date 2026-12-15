// Stand-in for libhackrf used to test GPSGen without hardware.
//
//   GPSGEN_LIBHACKRF=/path/libhackrf_mock.so MOCK_HACKRF_OUT=/tmp/tx.bin gpsgen
//
// hackrf_start_tx() calls the transfer callback from a thread at the real
// sample rate (262144-byte transfers, as the real library) and appends the
// bytes to MOCK_HACKRF_OUT when set. Every call is logged on stderr.

#include <atomic>
#include <cstdarg>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <vector>

extern "C" {
struct hackrf_device
{
    int dummy;
};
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

namespace {
hackrf_device g_dev;
std::atomic<bool> g_streaming{false};
std::atomic<bool> g_open{false};
std::thread g_thread;
double g_rate = 10e6;
FILE *g_out = nullptr;

void logf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void logf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "[mock_hackrf] ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
}
} // namespace

#define EXPORT extern "C" __attribute__((visibility("default")))

EXPORT int hackrf_init() { logf("init"); return 0; }
EXPORT int hackrf_exit() { return 0; }
EXPORT int hackrf_open(hackrf_device **d)
{
    if (getenv("MOCK_HACKRF_ABSENT")) {
        logf("open -> NOT_FOUND");
        return -5;
    }
    if (g_open.exchange(true)) {
        logf("open -> BUSY");
        return -6;
    }
    *d = &g_dev;
    logf("open");
    return 0;
}
EXPORT int hackrf_close(hackrf_device *)
{
    g_open = false;
    logf("close");
    return 0;
}
EXPORT int hackrf_start_tx(hackrf_device *dev, hackrf_sample_block_cb_fn cb, void *ctx)
{
    const char *path = getenv("MOCK_HACKRF_OUT");
    g_out = path ? fopen(path, "wb") : nullptr;
    g_streaming = true;
    logf("start_tx at %.1f S/s, output %s", g_rate, path ? path : "(none)");
    g_thread = std::thread([dev, cb, ctx] {
        std::vector<uint8_t> buf(262144);
        hackrf_transfer t{dev, buf.data(), static_cast<int>(buf.size()), 0, nullptr, ctx};
        const double period = buf.size() / 2.0 / g_rate;
        auto next = std::chrono::steady_clock::now();
        while (g_streaming) {
            if (cb(&t) != 0)
                break;
            if (g_out)
                fwrite(buf.data(), 1, static_cast<size_t>(t.valid_length), g_out);
            next += std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(period));
            std::this_thread::sleep_until(next);
        }
    });
    return 0;
}
EXPORT int hackrf_stop_tx(hackrf_device *)
{
    g_streaming = false;
    if (g_thread.joinable())
        g_thread.join();
    if (g_out) {
        fclose(g_out);
        g_out = nullptr;
    }
    logf("stop_tx");
    return 0;
}
EXPORT int hackrf_is_streaming(hackrf_device *) { return g_streaming ? 1 : -1003; }
EXPORT int hackrf_set_freq(hackrf_device *, uint64_t f) { logf("set_freq %llu", (unsigned long long)f); return 0; }
EXPORT int hackrf_set_sample_rate(hackrf_device *, double r) { g_rate = r; logf("set_sample_rate %.3f", r); return 0; }
EXPORT int hackrf_set_baseband_filter_bandwidth(hackrf_device *, uint32_t bw) { logf("set_bb_bw %u", bw); return 0; }
EXPORT uint32_t hackrf_compute_baseband_filter_bw(uint32_t bw) { return bw; }
EXPORT int hackrf_set_txvga_gain(hackrf_device *, uint32_t g) { logf("set_txvga_gain %u", g); return 0; }
EXPORT int hackrf_set_amp_enable(hackrf_device *, uint8_t v) { logf("set_amp_enable %u", v); return 0; }
EXPORT int hackrf_set_antenna_enable(hackrf_device *, uint8_t v) { logf("set_antenna_enable %u", v); return 0; }
EXPORT int hackrf_board_id_read(hackrf_device *, uint8_t *id) { *id = 2; return 0; }
EXPORT const char *hackrf_board_id_name(int) { return "HackRF One (mock)"; }
EXPORT int hackrf_version_string_read(hackrf_device *, char *v, uint8_t n)
{
    snprintf(v, n, "mock-2024.02.1");
    return 0;
}
EXPORT const char *hackrf_error_name(int e)
{
    switch (e) {
    case -5:
        return "HACKRF_ERROR_NOT_FOUND";
    case -6:
        return "HACKRF_ERROR_BUSY";
    case -1003:
        return "HACKRF_ERROR_STREAMING_STOPPED";
    default:
        return "HACKRF_ERROR_OTHER";
    }
}
EXPORT const char *hackrf_library_version() { return "mock"; }
EXPORT const char *hackrf_library_release() { return "mock-release"; }
EXPORT int hackrf_get_clkin_status(hackrf_device *, uint8_t *s)
{
    *s = 0;
    return 0;
}
EXPORT int hackrf_board_partid_serialno_read(hackrf_device *, read_partid_serialno_t *s)
{
    memset(s, 0, sizeof(*s));
    s->serial_no[2] = 0x1234abcd;
    s->serial_no[3] = 0x5678ef01;
    return 0;
}
