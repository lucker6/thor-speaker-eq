package io.github.lucker6.thorspeakereq;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.util.concurrent.TimeUnit;

/**
 * Runs shell commands as root: through AYN's stock PServer service when it exists (no root
 * manager or grant needed), else through su (KernelSU). Never both for one command, so a toggle
 * cannot run twice.
 */
final class Root {
    private Root() {
    }

    /** Runs a command via su; returns stdout, or null on failure (no root, timeout, exit != 0). */
    static String su(String cmd) {
        return PServer.available() ? PServer.exec(cmd) : viaSu(cmd);
    }

    private static String viaSu(String cmd) {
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
