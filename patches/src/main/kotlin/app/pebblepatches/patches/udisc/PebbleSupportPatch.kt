package app.pebblepatches.patches.udisc

import app.morphe.patcher.extensions.InstructionExtensions.addInstruction
import app.morphe.patcher.patch.booleanOption
import app.morphe.patcher.patch.patch
import app.morphe.patcher.patch.resourceXml
import app.morphe.patcher.util.returnEarly
import app.pebblepatches.patches.shared.Constants.COMPATIBILITY_UDISC

private const val EXTENSION_CLASS = "Lapp/pebblepatches/extension/udisc/PebbleBridge;"
private const val LISTENER_SERVICE = "app.pebblepatches.extension.udisc.UDiscPebbleListenerService"

private const val PEBBLEKIT_SEND_DATA = "io.rebble.pebblekit2.SEND_DATA_TO_WATCH"
private const val PEBBLEKIT_RECEIVE_DATA = "io.rebble.pebblekit2.RECEIVE_DATA_FROM_WATCH"

@Suppress("unused")
val pebbleSupportPatch = patch(
    name = "Pebble support",
    description = "Adds scoring on Pebble smartwatches. Requires the UDisc Pebble watchapp and the Pebble phone app.",
    default = true,
) {
    compatibleWith(COMPATIBILITY_UDISC)

    extendWith("extensions/udisc.mpe")

    val openWatchappOnRoundStart by booleanOption(
        key = "openWatchappOnRoundStart",
        default = true,
        title = "Open watchapp when a round starts",
        description = "Opens the UDisc watchapp on the Pebble when a round starts on the phone, " +
                "and closes it when the round ends.",
    )

    execute {
        UDiscApplicationOnCreateFingerprint.method.addInstruction(
            0,
            "invoke-static { p0 }, $EXTENSION_CLASS->onApplicationCreate(Landroid/content/Context;)V",
        )

        // Inserted right before the platform loop: every path past the UDisc Pro check runs it once,
        // and no branch targets it. p2 is the ScorecardMessageExt.
        TransferScorecardToCompanionAppsFingerprint.let {
            it.method.addInstruction(
                it.instructionMatches.first().index,
                "invoke-static { p2 }, $EXTENSION_CLASS->onScorecard(Ljava/lang/Object;)V",
            )
        }

        SendHoleUpdateFingerprint.method.addInstruction(
            0,
            "invoke-static { p1 }, $EXTENSION_CLASS->onPhoneHoleChanged(I)V",
        )

        if (openWatchappOnRoundStart == false) {
            IsAutoOpenEnabledFingerprint.method.returnEarly(false)
        }

        resourceXml("AndroidManifest.xml").use { manifest ->
            // Android 11+ hides the Pebble app's PebbleKit service unless it's declared.
            val queries = manifest.elements("queries").firstOrNull() ?: manifest.root.appendChild("queries")
            queries.appendChild("intent") {
                appendChild("action") { setAttribute("android:name", PEBBLEKIT_SEND_DATA) }
            }

            // The Pebble app binds this service to deliver messages from the watchapp.
            manifest.elements("application").first().appendChild("service") {
                setAttribute("android:name", LISTENER_SERVICE)
                setAttribute("android:exported", "true")
                appendChild("intent-filter") {
                    appendChild("action") { setAttribute("android:name", PEBBLEKIT_RECEIVE_DATA) }
                }
            }
        }
    }
}
