package io.github.lucker6.thorspeakereq;

import android.content.SharedPreferences;
import android.os.Handler;
import android.os.Looper;
import android.service.quicksettings.Tile;
import android.service.quicksettings.TileService;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.util.concurrent.TimeUnit;

/**
 * Quick settings tile for the thor-speaker-eq KernelSU module.
 *
 * The tile only runs while the quick settings panel is open or the tile is tapped;
 * no background service. On tap it flips the property read by the audio effect.
 */
public class EqTileService extends TileService {
    private static final String PROP = "persist.vendor.audio.thoreq.enable";
    private static final String PREFS = "state";
    private static final String KEY_ON = "on";

    private final Handler main = new Handler(Looper.getMainLooper());

    @Override
    public void onTileAdded() {
        refreshFromSystem();
    }

    @Override
    public void onStartListening() {
        // Cached state: no root call each time the panel opens.
        render(prefs().getBoolean(KEY_ON, true), true);
    }

    @Override
    public void onClick() {
        new Thread(() -> {
            String cur = su("getprop " + PROP);
            if (cur == null) {
                main.post(() -> render(prefs().getBoolean(KEY_ON, true), false));
                return;
            }
            boolean on = !"0".equals(cur.trim());
            boolean next = !on;
            boolean ok = su("setprop " + PROP + " " + (next ? "1" : "0")) != null;
            boolean state = ok ? next : on;
            prefs().edit().putBoolean(KEY_ON, state).apply();
            main.post(() -> render(state, ok));
        }).start();
    }

    private void refreshFromSystem() {
        new Thread(() -> {
            String cur = su("getprop " + PROP);
            boolean ok = cur != null;
            boolean on = !ok || !"0".equals(cur.trim());
            if (ok) {
                prefs().edit().putBoolean(KEY_ON, on).apply();
            }
            main.post(() -> render(on, ok));
        }).start();
    }

    private void render(boolean on, boolean rootOk) {
        Tile tile = getQsTile();
        if (tile == null) {
            return;
        }
        tile.setState(on ? Tile.STATE_ACTIVE : Tile.STATE_INACTIVE);
        tile.setSubtitle(rootOk ? null : getString(R.string.no_root));
        tile.updateTile();
    }

    private SharedPreferences prefs() {
        return getSharedPreferences(PREFS, MODE_PRIVATE);
    }

    /** Runs a command via su; returns stdout, or null on failure. */
    private static String su(String cmd) {
        Process p = null;
        try {
            p = new ProcessBuilder("su", "-c", cmd).redirectErrorStream(true).start();
            StringBuilder out = new StringBuilder();
            try (BufferedReader r = new BufferedReader(new InputStreamReader(p.getInputStream()))) {
                String line;
                while ((line = r.readLine()) != null) {
                    out.append(line).append('\n');
                }
            }
            if (!p.waitFor(5, TimeUnit.SECONDS) || p.exitValue() != 0) {
                return null;
            }
            return out.toString();
        } catch (Exception e) {
            return null;
        } finally {
            if (p != null) {
                p.destroy();
            }
        }
    }
}
