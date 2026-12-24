package epp;

import java.io.BufferedReader;
import java.io.FileReader;

/**
 * Wide-screen CarPlay's physical width. updateLCDPhysicalSize multiplies the panel width by
 * (double) 0.67f, the 1280-of-1920 picture. 100% keeps that. A larger percent reports a smaller
 * width, so the picture draws larger. Read once, the first time DiPO's process asks.
 * /data/nemesis/epp/settings: scale_mode=0 uses scale_global, anything else uses carplay_scale.
 * Index 0..6 is 70%..130%. 3, missing or anything else is 100%.
 */
public final class CarPlayScale {
    /** the const-wide in e/a/i.nb, which is (double) 0.67f */
    static final double STOCK = Double.longBitsToDouble(0x3fe570a3e0000000L);
    /** same stops as AaScale and the Custom Scaling row */
    static final int[] PCT = {70, 80, 90, 100, 110, 120, 130};
    private static final double F = from(chosen(read("scale_mode"), read("scale_global"), read("carplay_scale")));

    private CarPlayScale() {}

    public static double factor() {
        // CarPlay is scaled in /info now (native/livepatch/screen); scaling the width here too would apply it twice
        return STOCK;
    }

    /** Global uses scale_global. Otherwise, or when that line is missing, the phone's own index. */
    static String chosen(String mode, String global, String own) {
        if ("0".equals(mode) && global != null) return global;
        return own;
    }

    static int percent(String v) {
        if (v != null && v.length() == 1) {
            int i = v.charAt(0) - '0';
            if (i >= 0 && i < PCT.length) return PCT[i];
        }
        return 100;
    }

    /** reported width. 100% is the stock 0.67; a larger picture is a smaller width. */
    static double from(String v) {
        int p = percent(v);
        return p == 100 ? STOCK : STOCK * 100.0 / p;
    }

    /** the key's value, or null without one */
    private static String read(String key) {
        BufferedReader r = null;
        try {
            r = new BufferedReader(new FileReader("/data/nemesis/epp/settings"));
            for (String l; (l = r.readLine()) != null;)
                if (l.startsWith(key + "="))
                    return l.substring(key.length() + 1).trim();
        } catch (Exception e) {
            // no file yet, or unreadable: stock
        } finally {
            if (r != null)
                try {
                    r.close();
                } catch (Exception e) {
                }
        }
        return null;
    }
}
