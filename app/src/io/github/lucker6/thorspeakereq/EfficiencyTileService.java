package io.github.lucker6.thorspeakereq;

import android.app.AlertDialog;
import android.os.Handler;
import android.os.Looper;
import android.service.quicksettings.Tile;

import java.util.Locale;

/**
 * Clock cap profiles of the thor-tuner module (efficiency.sh). A tap opens a list of the profiles
 * (like AYN's performance mode tile): off, efficient (knee), max efficiency (best performance per
 * watt); the current one is checked. Each entry shows the CPU cluster and GPU caps read from
 * thor-tuner.conf, so the list matches the device configuration.
 */
public class EfficiencyTileService extends ScriptTileService {
    private static final String[] COMMANDS = {"off", "on", "max"};
    private static final String[] STATES = {"off", "on eco", "on max"};
    private static final String CONF = "/data/adb/thor-tuner.conf";
    private final Handler main = new Handler(Looper.getMainLooper());

    @Override
    String script() {
        return "/data/adb/modules/thor-tuner/efficiency.sh";
    }

    @Override
    public void onClick() {
        if (isLocked()) {
            unlockAndRun(this::load);
        } else {
            load();
        }
    }

    /** Reads the EFFICIENCY_* caps in the background, then shows the list. */
    private void load() {
        new Thread(() -> {
            String conf = Root.su("grep '^EFFICIENCY_' " + CONF);
            main.post(() -> choose(conf != null ? conf : ""));
        }).start();
    }

    private static String value(String conf, String key) {
        for (String line : conf.split("\n")) {
            if (line.startsWith(key + "=")) {
                return line.substring(key.length() + 1).replace("\"", "").replace("'", "").trim();
            }
        }
        return "";
    }

    /** "3:2323200 7:2841600" + "550" -> "CPU gold 2.32 · prime 2.84 GHz · GPU 550 MHz". */
    static String caps(String cpu, String gpu) {
        StringBuilder b = new StringBuilder();
        for (String pf : cpu.split("\\s+")) {
            int c = pf.indexOf(':');
            if (c <= 0) {
                continue;
            }
            String p = pf.substring(0, c);
            String name = p.equals("0") ? "silver" : p.equals("3") ? "gold" : p.equals("7") ? "prime" : "cpu" + p;
            try {
                double ghz = Long.parseLong(pf.substring(c + 1)) / 1e6;
                b.append(b.length() == 0 ? "CPU " : " · ").append(name).append(' ')
                        .append(String.format(Locale.ROOT, "%.2f", ghz));
            } catch (NumberFormatException e) {
                // skip malformed entry
            }
        }
        if (b.length() > 0) {
            b.append(" GHz");
        }
        if (!gpu.isEmpty()) {
            b.append(b.length() == 0 ? "" : " · ").append("GPU ").append(gpu).append(" MHz");
        }
        return b.toString();
    }

    private String item(int name, String caps) {
        return caps.isEmpty() ? getString(name) : getString(name) + "\n" + caps;
    }

    private void choose(String conf) {
        String cur = cachedState();
        int checked = -1;
        for (int i = 0; i < STATES.length; i++) {
            if (STATES[i].equals(cur)) {
                checked = i;
            }
        }
        String[] items = {getString(R.string.efficiency_off),
                item(R.string.efficiency_eco, caps(value(conf, "EFFICIENCY_CPU_MAX"),
                        value(conf, "EFFICIENCY_GPU_MAX_MHZ"))),
                item(R.string.efficiency_max, caps(value(conf, "EFFICIENCY_MAX_CPU_MAX"),
                        value(conf, "EFFICIENCY_MAX_GPU_MAX_MHZ")))};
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
