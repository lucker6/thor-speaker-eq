package io.github.lucker6.thorspeakereq;

import android.content.SharedPreferences;
import android.os.Handler;
import android.os.Looper;
import android.service.quicksettings.Tile;
import android.service.quicksettings.TileService;

/**
 * Quick settings tile for the display saturation of the thor-tuner KernelSU module
 * (DISPLAY_SATURATION in /data/adb/thor-tuner.conf). On = configured value, off = stock 1.0.
 * Runs only while the panel is open or the tile is tapped.
 */
public class SaturationTileService extends TileService {
    private static final String SCRIPT = "/data/adb/modules/thor-tuner/saturation.sh";
    private static final String PREFS = "saturation";
    private static final String KEY_STATE = "state"; // "on 0.8", "off", "unconfigured", "error"

    private final Handler main = new Handler(Looper.getMainLooper());

    @Override
    public void onTileAdded() {
        run("status");
    }

    @Override
    public void onStartListening() {
        String cached = prefs().getString(KEY_STATE, null);
        if (cached == null || !(cached.startsWith("on") || cached.equals("off"))) {
            run("status"); // unknown or broken before: check again
        } else {
            render(cached);
        }
    }

    @Override
    public void onClick() {
        run("toggle");
    }

    private void run(String cmd) {
        new Thread(() -> {
            String out = Root.su("sh " + SCRIPT + " " + cmd);
            String state;
            if (out == null) {
                // exit 3 = DISPLAY_SATURATION not set; anything else = no root or no module
                String st = Root.su("sh " + SCRIPT + " status; echo rc=$?");
                state = st != null && st.contains("unconfigured") ? "unconfigured" : "error";
            } else {
                state = out.trim();
            }
            prefs().edit().putString(KEY_STATE, state).apply();
            main.post(() -> render(state));
        }).start();
    }

    private void render(String state) {
        Tile tile = getQsTile();
        if (tile == null) {
            return;
        }
        if (state.startsWith("on")) {
            tile.setState(Tile.STATE_ACTIVE);
            tile.setSubtitle(percent(state.substring(2).trim()));
        } else if (state.equals("off")) {
            tile.setState(Tile.STATE_INACTIVE);
            tile.setSubtitle(getString(R.string.saturation_stock));
        } else {
            tile.setState(Tile.STATE_INACTIVE);
            tile.setSubtitle(getString(state.equals("unconfigured")
                    ? R.string.saturation_unconfigured : R.string.saturation_error));
        }
        tile.updateTile();
    }

    private static String percent(String value) {
        try {
            return Math.round(Float.parseFloat(value) * 100f) + " %";
        } catch (NumberFormatException e) {
            return value;
        }
    }

    private SharedPreferences prefs() {
        return getSharedPreferences(PREFS, MODE_PRIVATE);
    }
}
