package app.pebblepatches.extension.shared;

import android.content.Context;
import android.content.SharedPreferences;
import android.util.Log;

/**
 * Makes GmsCore's map renderer connect to the GmsCore that the app was patched for.
 *
 * <p>The renderer runs inside the app and stores the package it gets location from in the app's own
 * preferences, without checking it again. After GmsCore changed its package name, or if it was not
 * installed yet when a map was first opened, the stored package is wrong and maps never show the
 * user's position.
 */
@SuppressWarnings("unused")
public final class GmsCoreConnection {
    private static final String TAG = "PebblePatches";

    /** Must match GMS_CORE_PACKAGE in the GmsCore support patch. */
    private static final String GMS_CORE_PACKAGE = "app.morphe.android.gms";

    /** From MultiConnectionKeeper in GmsCore. */
    private static final String PREFERENCES_NAME = "org.microg.gms_connection";
    private static final String TARGET_KEY = "target";

    private GmsCoreConnection() {
    }

    /** Must run before the first map is created. */
    public static void clearStaleTarget(Context context) {
        try {
            SharedPreferences preferences = context.getSharedPreferences(PREFERENCES_NAME, Context.MODE_PRIVATE);
            String target = preferences.getString(TARGET_KEY, null);
            if (target == null || target.equals(GMS_CORE_PACKAGE)) return;
            preferences.edit().remove(TARGET_KEY).apply();
            Log.i(TAG, "Cleared stale GmsCore target " + target);
        } catch (Exception e) {
            Log.w(TAG, "Cannot check the GmsCore target", e);
        }
    }
}
