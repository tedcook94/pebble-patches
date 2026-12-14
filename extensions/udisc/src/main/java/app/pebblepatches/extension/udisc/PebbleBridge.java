package app.pebblepatches.extension.udisc;

import android.content.Context;
import android.util.Log;

/**
 * Connects UDisc's watch scorecard sync to Pebble watches through PebbleKit Android 2.
 */
@SuppressWarnings("unused")
public final class PebbleBridge {
    private static final String TAG = "PebbleBridge";

    private PebbleBridge() {
    }

    /**
     * Called at the start of {@code UDiscApplication.onCreate()}.
     */
    public static void onApplicationCreate(Context context) {
        // Placeholder until the bridge is built; this log line confirms the extension was merged.
        Log.i(TAG, "Pebble bridge loaded");
    }
}
