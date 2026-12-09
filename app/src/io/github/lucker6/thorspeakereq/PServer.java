package io.github.lucker6.thorspeakereq;

import android.os.IBinder;
import android.os.Parcel;

/**
 * AYN's stock root service "PServerBinder" (/system/bin/pservice, runs as root on every AYN Thor
 * firmware, also without KernelSU). Transaction 0 takes a string array {command, capture}: with
 * capture "1" the command's output comes back as a byte array, with "0" nothing is returned.
 * No exit code is returned, so exec() appends one. AYN's binder checks no caller: every app on
 * the device can use it; this app only runs the fixed thor-tuner / EQ commands.
 */
final class PServer {
    private static final String RC = "__thor_rc=";

    private PServer() {
    }

    /** True if AYN's service is registered (it is on stock firmware). */
    static boolean available() {
        return binder() != null;
    }

    private static IBinder binder() {
        try {
            Object b = Class.forName("android.os.ServiceManager")
                    .getMethod("getService", String.class).invoke(null, "PServerBinder");
            return b instanceof IBinder ? (IBinder) b : null;
        } catch (ReflectiveOperationException | RuntimeException e) {
            return null;
        }
    }

    /** Runs a command as root; returns its output (stdout + stderr) if it exited with 0, else null. */
    static String exec(String cmd) {
        byte[] raw = transact("(" + cmd + ") 2>&1; echo " + RC + "$?", "1");
        if (raw == null) {
            return null;
        }
        String out = new String(raw, java.nio.charset.StandardCharsets.UTF_8);
        int i = out.lastIndexOf(RC);
        if (i < 0 || !out.substring(i + RC.length()).trim().equals("0")) {
            return null;
        }
        return out.substring(0, i);
    }

    /** Starts a command as root without waiting for it (output discarded); false if unavailable. */
    static boolean spawn(String cmd) {
        return transact("(" + cmd + ") </dev/null >/dev/null 2>&1 &", "0") != null;
    }

    private static byte[] transact(String cmd, String capture) {
        IBinder b = binder();
        if (b == null) {
            return null;
        }
        Parcel data = Parcel.obtain();
        Parcel reply = Parcel.obtain();
        try {
            data.writeStringArray(new String[] {cmd, capture});
            if (!b.transact(0, data, reply, 0)) {
                return null;
            }
            if (capture.equals("0")) {
                return new byte[0];
            }
            byte[] out = reply.dataAvail() > 0 ? reply.createByteArray() : null;
            return out != null ? out : new byte[0];
        } catch (Exception e) {
            return null;
        } finally {
            data.recycle();
            reply.recycle();
        }
    }
}
