package io.github.lucker6.thorspeakereq;

import android.service.quicksettings.Tile;

/**
 * lmkd protection of visible apps (thor-tuner lmkd.sh): when on, Android's low memory killer
 * stops at background apps and leaves the app on the other screen alone.
 */
public class LmkdTileService extends ScriptTileService {
    @Override
    String script() {
        return "/data/adb/modules/thor-tuner/lmkd.sh";
    }

    @Override
    void render(Tile tile, String state) {
        if (state.equals("on")) {
            tile.setState(Tile.STATE_ACTIVE);
            tile.setSubtitle(getString(R.string.lmkd_on));
        } else if (state.equals("off")) {
            tile.setState(Tile.STATE_INACTIVE);
            tile.setSubtitle(getString(R.string.lmkd_off));
        } else {
            tile.setState(Tile.STATE_INACTIVE);
            tile.setSubtitle(getString(R.string.lmkd_error));
        }
    }
}
