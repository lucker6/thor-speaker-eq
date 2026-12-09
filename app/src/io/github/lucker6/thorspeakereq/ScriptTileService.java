package io.github.lucker6.thorspeakereq;

import android.content.SharedPreferences;
import android.os.Handler;
import android.os.Looper;
import android.service.quicksettings.Tile;
import android.service.quicksettings.TileService;

/**
 * Quick settings tile backed by a thor-tuner script that prints its state ("on ...", "off" or
 * "unconfigured" with exit 3) for "status" and "toggle". The last state is cached, so the tile
 * runs su only when tapped or when the cached state is unknown.
 */
abstract class ScriptTileService extends TileService {
    private final Handler main = new Handler(Looper.getMainLooper());

    /** Absolute path of the script. */
    abstract String script();

    /** Shows the state ("on ...", "off", "unconfigured" or "error") on the tile. */
    abstract void render(Tile tile, String state);

    @Override
    public void onTileAdded() {
        run("status");
    }

    @Override
    public void onStartListening() {
        String cached = prefs().getString("state", null);
        if (cached == null || !(cached.startsWith("on") || cached.equals("off"))) {
            run("status");
        } else {
            show(cached);
        }
    }

    @Override
    public void onClick() {
        run("toggle");
    }

    /** Runs the script with cmd in the background and shows the state it prints. */
    void run(String cmd) {
        new Thread(() -> {
            String out = Root.su("sh " + script() + " " + cmd);
            String state;
            if (out == null) {
                String st = Root.su("sh " + script() + " status; echo rc=$?");
                state = st != null && st.contains("unconfigured") ? "unconfigured" : "error";
            } else {
                state = out.trim();
            }
            prefs().edit().putString("state", state).apply();
            main.post(() -> show(state));
        }).start();
    }

    /** Last state the script printed, or "" if unknown. */
    String cachedState() {
        String s = prefs().getString("state", null);
        return s != null ? s : "";
    }

    private void show(String state) {
        Tile tile = getQsTile();
        if (tile == null) {
            return;
        }
        render(tile, state);
        tile.updateTile();
    }

    private SharedPreferences prefs() {
        return getSharedPreferences(getClass().getSimpleName(), MODE_PRIVATE);
    }
}
