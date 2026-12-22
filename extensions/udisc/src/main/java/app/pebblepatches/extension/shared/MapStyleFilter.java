package app.pebblepatches.extension.shared;

import android.app.Application;
import android.content.pm.PackageManager;
import android.util.Log;

/**
 * Skips GoogleMap.setMapStyle on GmsCore versions whose map renderer crashes on it.
 *
 * <p>MicroG-RE's Mapbox renderer reloads the whole style on setMapStyle, and from 7.6.2 that reload can
 * crash natively on a map with markers (https://github.com/MorpheApp/MicroG-RE/issues/440). On those
 * versions maps keep GmsCore's default style.
 */
@SuppressWarnings("unused")
public final class MapStyleFilter {
    private static final String TAG = "PebblePatches";

    /** Must match GMS_CORE_PACKAGE in the GmsCore support patch. */
    private static final String GMS_CORE_PACKAGE = "app.revanced.android.gms";

    /** First GmsCore version with the crash. */
    private static final int[] BROKEN_SINCE = {7, 6, 2};

    /** First GmsCore version with the crash fixed, or null while it isn't. */
    private static final int[] FIXED_IN = null;

    private static Boolean skipMapStyle;

    private MapStyleFilter() {
    }

    /**
     * @param map   The GoogleMap the style is set on.
     * @param style The new MapStyleOptions.
     * @return Whether to call setMapStyle.
     */
    public static synchronized boolean shouldSetMapStyle(Object map, Object style) {
        if (skipMapStyle == null) {
            skipMapStyle = isBrokenVersion(gmsCoreVersion());
        }
        return !skipMapStyle;
    }

    private static String gmsCoreVersion() {
        try {
            Application app = (Application) Class.forName("android.app.ActivityThread")
                    .getMethod("currentApplication").invoke(null);
            return app.getPackageManager().getPackageInfo(GMS_CORE_PACKAGE, 0).versionName;
        } catch (PackageManager.NameNotFoundException e) {
            return null;
        } catch (Exception e) {
            Log.w(TAG, "Cannot read the GmsCore version", e);
            return null;
        }
    }

    /** An unknown or unreadable version counts as broken, because a skipped style is harmless. */
    static boolean isBrokenVersion(String versionName) {
        int[] version = parseVersion(versionName);
        boolean broken = version == null
                || (compare(version, BROKEN_SINCE) >= 0 && (FIXED_IN == null || compare(version, FIXED_IN) < 0));
        Log.i(TAG, "GmsCore " + versionName + (broken ? ": skipping map styles" : ": map styles enabled"));
        return broken;
    }

    /** Parses the leading numbers of a version name such as "7.6.3-dev.2" into {7, 6, 3}. */
    private static int[] parseVersion(String versionName) {
        if (versionName == null) return null;
        String[] parts = versionName.split("[^0-9]+", -1);
        int count = 0;
        while (count < parts.length && count < 3 && !parts[count].isEmpty()) count++;
        if (count == 0) return null;
        int[] version = new int[3];
        for (int i = 0; i < count; i++) version[i] = Integer.parseInt(parts[i]);
        return version;
    }

    private static int compare(int[] a, int[] b) {
        for (int i = 0; i < 3; i++) {
            if (a[i] != b[i]) return Integer.compare(a[i], b[i]);
        }
        return 0;
    }
}
