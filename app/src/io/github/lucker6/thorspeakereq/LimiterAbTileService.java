package io.github.lucker6.thorspeakereq;

import android.content.SharedPreferences;
import android.os.Handler;
import android.os.Looper;
import android.service.quicksettings.Tile;
import android.service.quicksettings.TileService;
import java.security.SecureRandom;

/**
 * Temporary blind listening test of the EQ limiter release: 500 ms (Joey's preset) against
 * 60 ms (ItsRetroPup's preset). A tap switches between "A" and "B"; which one is 60 ms is
 * chosen at random on the first tap and only stored in the app's preferences.
 */
public class LimiterAbTileService extends TileService {
    private static final String PROP = "persist.vendor.audio.thoreq.limiter_release_ms";
    private final Handler main = new Handler(Looper.getMainLooper());

    @Override
    public void onStartListening() {
        show(prefs().getString("cur", ""), true);
    }

    @Override
    public void onClick() {
        SharedPreferences p = prefs();
        if (!p.contains("a_ms")) {
            p.edit().putInt("a_ms", new SecureRandom().nextBoolean() ? 60 : 500).apply();
        }
        String next = "A".equals(p.getString("cur", "")) ? "B" : "A";
        int aMs = p.getInt("a_ms", 500);
        int ms = next.equals("A") ? aMs : (aMs == 60 ? 500 : 60);
        new Thread(() -> {
            boolean ok = Root.su("setprop " + PROP + " " + ms) != null;
            if (ok) {
                p.edit().putString("cur", next).apply();
            }
            main.post(() -> show(ok ? next : p.getString("cur", ""), ok));
        }).start();
    }

    private void show(String cur, boolean ok) {
        Tile tile = getQsTile();
        if (tile == null) {
            return;
        }
        tile.setState(cur.isEmpty() ? Tile.STATE_INACTIVE : Tile.STATE_ACTIVE);
        tile.setSubtitle(ok ? (cur.isEmpty() ? getString(R.string.ab_start) : cur)
                : getString(R.string.no_root));
        tile.updateTile();
    }

    private SharedPreferences prefs() {
        return getSharedPreferences("LimiterAb", MODE_PRIVATE);
    }
}
