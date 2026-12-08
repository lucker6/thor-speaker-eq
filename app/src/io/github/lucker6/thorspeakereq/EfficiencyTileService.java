package io.github.lucker6.thorspeakereq;

import android.service.quicksettings.Tile;

/**
 * Clock cap profiles of the thor-tuner module (efficiency.sh). Each tap cycles
 * off -> efficient (knee) -> max efficiency (best performance per watt) -> off.
 */
public class EfficiencyTileService extends ScriptTileService {
    @Override
    String script() {
        return "/data/adb/modules/thor-tuner/efficiency.sh";
    }

    @Override
    void render(Tile tile, String state) {
        if (state.equals("on eco")) {
            tile.setState(Tile.STATE_ACTIVE);
            tile.setSubtitle(getString(R.string.efficiency_eco));
        } else if (state.equals("on max")) {
            tile.setState(Tile.STATE_ACTIVE);
            tile.setSubtitle(getString(R.string.efficiency_max));
        } else if (state.equals("off")) {
            tile.setState(Tile.STATE_INACTIVE);
            tile.setSubtitle(getString(R.string.efficiency_off));
        } else {
            tile.setState(Tile.STATE_INACTIVE);
            tile.setSubtitle(getString(state.equals("unconfigured")
                    ? R.string.efficiency_unconfigured : R.string.tuner_error));
        }
    }
}
