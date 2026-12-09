package io.github.lucker6.thorspeakereq;

import android.app.AlertDialog;
import android.service.quicksettings.Tile;

/**
 * Clock cap profiles of the thor-tuner module (efficiency.sh). A tap opens a list of the profiles
 * (like AYN's performance mode tile): off, efficient (knee), max efficiency (best performance per
 * watt); the current one is checked.
 */
public class EfficiencyTileService extends ScriptTileService {
    private static final String[] COMMANDS = {"off", "on", "max"};
    private static final String[] STATES = {"off", "on eco", "on max"};

    @Override
    String script() {
        return "/data/adb/modules/thor-tuner/efficiency.sh";
    }

    @Override
    public void onClick() {
        if (isLocked()) {
            unlockAndRun(this::choose);
        } else {
            choose();
        }
    }

    private void choose() {
        String cur = cachedState();
        int checked = -1;
        for (int i = 0; i < STATES.length; i++) {
            if (STATES[i].equals(cur)) {
                checked = i;
            }
        }
        String[] items = {getString(R.string.efficiency_off), getString(R.string.efficiency_eco),
                getString(R.string.efficiency_max)};
        AlertDialog dialog = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
                .setTitle(R.string.efficiency_label)
                .setSingleChoiceItems(items, checked, (d, which) -> {
                    d.dismiss();
                    run(COMMANDS[which]);
                })
                .setNegativeButton(android.R.string.cancel, null)
                .create();
        showDialog(dialog);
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
