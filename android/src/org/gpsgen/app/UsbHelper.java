package org.gpsgen.app;

import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.hardware.usb.UsbDevice;
import android.hardware.usb.UsbDeviceConnection;
import android.hardware.usb.UsbManager;
import android.os.Build;

/**
 * HackRF access through the Android USB host API.
 *
 * Non-root apps cannot enumerate USB devices themselves: the device is found
 * and opened here, and its usbfs file descriptor is handed to libhackrf
 * (hackrf_open_by_fd). The connection must stay open while libhackrf uses it.
 */
public final class UsbHelper {
    public static final int NO_DEVICE = -1;
    public static final int PERMISSION_PENDING = -2;
    public static final int OPEN_FAILED = -3;

    private static final String ACTION_USB_PERMISSION = "org.gpsgen.app.USB_PERMISSION";
    private static final int HACKRF_VID = 0x1d50;
    private static final int PID_HACKRF_ONE = 0x6089;
    private static final int PID_JAWBREAKER = 0x604b;
    private static final int PID_RAD1O = 0xcc15;
    private static final long PERMISSION_RETRY_MS = 4000;

    private static UsbDeviceConnection sConnection;
    private static long sLastPermissionRequest;

    private UsbHelper() {
    }

    private static UsbManager manager(Context ctx) {
        return (UsbManager) ctx.getSystemService(Context.USB_SERVICE);
    }

    private static UsbDevice findHackRf(UsbManager m) {
        if (m == null)
            return null;
        for (UsbDevice d : m.getDeviceList().values()) {
            if (d.getVendorId() != HACKRF_VID)
                continue;
            final int pid = d.getProductId();
            if (pid == PID_HACKRF_ONE || pid == PID_JAWBREAKER || pid == PID_RAD1O)
                return d;
        }
        return null;
    }

    /**
     * Opens the HackRF. Returns its usbfs file descriptor (&gt;= 0), or
     * NO_DEVICE, PERMISSION_PENDING (the system dialog has been shown) or
     * OPEN_FAILED.
     */
    public static synchronized int open(Context ctx) {
        final UsbManager m = manager(ctx);
        final UsbDevice d = findHackRf(m);
        if (d == null)
            return NO_DEVICE;
        if (!m.hasPermission(d)) {
            requestPermission(ctx, m, d);
            return PERMISSION_PENDING;
        }
        closeConnection();
        sConnection = m.openDevice(d);
        if (sConnection == null)
            return OPEN_FAILED;
        return sConnection.getFileDescriptor();
    }

    /** Closes the connection opened by open(); call after hackrf_close(). */
    public static synchronized void closeConnection() {
        if (sConnection != null) {
            sConnection.close();
            sConnection = null;
        }
    }

    private static void requestPermission(Context ctx, UsbManager m, UsbDevice d) {
        final long now = System.currentTimeMillis();
        if (now - sLastPermissionRequest < PERMISSION_RETRY_MS)
            return; // the dialog is probably still on screen
        sLastPermissionRequest = now;
        // Explicit intent (required for mutable PendingIntents on Android 14):
        // the system fills in EXTRA_DEVICE / EXTRA_PERMISSION_GRANTED.
        final Intent intent = new Intent(ACTION_USB_PERMISSION).setPackage(ctx.getPackageName());
        int flags = 0;
        if (Build.VERSION.SDK_INT >= 31)
            flags |= PendingIntent.FLAG_MUTABLE;
        final PendingIntent pi = PendingIntent.getBroadcast(ctx, 0, intent, flags);
        m.requestPermission(d, pi);
    }
}
