package io.github.lucker6.thorspeakereq;

import android.service.quicksettings.Tile;

/** Fan controller of the thor-tuner module (fan.sh): on = measured Thor curve, off = AYN's. */
public class FanTileService extends ScriptTileService {
    @Override
    String script() {
        return "/data/adb/modules/thor-tuner/fan.sh";
    }

    @Override
    void render(Tile tile, String state) {
        if (state.startsWith("on")) {
            tile.setState(Tile.STATE_ACTIVE);
            tile.setSubtitle(getString(R.string.fan_on));
        } else if (state.equals("off")) {
            tile.setState(Tile.STATE_INACTIVE);
            tile.setSubtitle(getString(R.string.fan_off));
        } else {
            tile.setState(Tile.STATE_INACTIVE);
            tile.setSubtitle(getString(state.equals("unconfigured")
                    ? R.string.fan_unconfigured : R.string.tuner_error));
        }
    }
}
