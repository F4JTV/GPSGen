#!/usr/bin/env python3
"""Adds hackrf_open_by_fd() to libhackrf (host/libhackrf/src) for Android.

A non-root Android app cannot enumerate USB devices: the system hands it a
usbfs file descriptor (UsbDeviceConnection.getFileDescriptor()), which
libusb wraps with libusb_wrap_sys_device(). On Android, libusb must also be
initialised without device discovery.

Usage: patch_libhackrf.py <hackrf source root>
The script is idempotent.
"""
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
src = root / "host" / "libhackrf" / "src"
c_path, h_path = src / "hackrf.c", src / "hackrf.h"
c, h = c_path.read_text(), h_path.read_text()

if "hackrf_open_by_fd" in c:
    print("libhackrf already patched")
    sys.exit(0)

init_old = """	libusb_error = libusb_init(&g_libusb_context);
	if (libusb_error != 0) {"""
init_new = """#ifdef __ANDROID__
	/* Android: no USB enumeration without root, devices are opened from
	 * the file descriptor granted by the UsbManager (hackrf_open_by_fd). */
	/* NO_DEVICE_DISCOVERY; named WEAK_AUTHORITY before libusb 1.0.24 */
	libusb_set_option(NULL, LIBUSB_OPTION_WEAK_AUTHORITY);
#endif
	libusb_error = libusb_init(&g_libusb_context);
	if (libusb_error != 0) {"""
assert init_old in c, "hackrf_init() not found"
c = c.replace(init_old, init_new, 1)

open_anchor = "int ADDCALL hackrf_open(hackrf_device** device)\n"
assert open_anchor in c, "hackrf_open() not found"
open_fd = """int ADDCALL hackrf_open_by_fd(int fd, hackrf_device** device)
{
	libusb_device_handle* usb_device = NULL;
	int result;

	if (device == NULL || fd < 0) {
		return HACKRF_ERROR_INVALID_PARAM;
	}
	result = libusb_wrap_sys_device(g_libusb_context, (intptr_t) fd, &usb_device);
	if (result != 0 || usb_device == NULL) {
		last_libusb_error = result;
		return HACKRF_ERROR_LIBUSB;
	}
	return hackrf_open_setup(usb_device, device);
}

"""
c = c.replace(open_anchor, open_fd + open_anchor, 1)

decl_anchor = "extern ADDAPI int ADDCALL hackrf_open_by_serial("
assert decl_anchor in h, "hackrf_open_by_serial() declaration not found"
decl = """/**
 * Open a HackRF from an already opened usbfs file descriptor (Android)
 * @param[in] fd file descriptor from UsbDeviceConnection.getFileDescriptor()
 * @param[out] device device handle
 * @return @ref HACKRF_SUCCESS on success or a @ref hackrf_error variant
 * @ingroup device
 */
extern ADDAPI int ADDCALL hackrf_open_by_fd(int fd, hackrf_device** device);

"""
h = h.replace(decl_anchor, decl + decl_anchor, 1)

if "#include <stdint.h>" not in c:
    c = "#include <stdint.h>\n" + c

c_path.write_text(c)
h_path.write_text(h)
print("libhackrf patched: hackrf_open_by_fd() added")
