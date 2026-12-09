package io.github.lucker6.thorspeakereq;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;

/**
 * Without KernelSU (e.g. stock kernel) nothing starts the thor-tuner module at boot. If its
 * service has not run in this boot (service.sh sets sys.thortuner.started first thing), start it
 * through AYN's PServer. Skipped when the module is disabled or PServer is missing.
 */
public class BootReceiver extends BroadcastReceiver {
    private static final String M = "/data/adb/modules/thor-tuner";

    @Override
    public void onReceive(Context context, Intent intent) {
        if (!Intent.ACTION_BOOT_COMPLETED.equals(intent.getAction()) || !PServer.available()) {
            return;
        }
        PendingResult pending = goAsync();
        new Thread(() -> {
            try {
                PServer.spawn("[ -f " + M + "/service.sh ] && [ ! -e " + M + "/disable ] && "
                        + "[ \"$(getprop sys.thortuner.started)\" != 1 ] && sh " + M + "/service.sh");
            } finally {
                pending.finish();
            }
        }).start();
    }
}
