// Android only: HackRF USB access through org.gpsgen.app.UsbHelper (Java).
#pragma once

#include <QString>

namespace AndroidUsb {

// Returns the usbfs file descriptor of the HackRF, or -1 with a reason
// (no device, permission dialog shown, open failure).
int openHackRf(QString *why);

// Releases the Java connection; call after hackrf_close().
void closeHackRf();

// Keeps the screen on while transmitting (USB host may be suspended with it).
void setKeepScreenOn(bool on);

} // namespace AndroidUsb
