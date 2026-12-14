package app.pebblepatches.patches.udisc

import app.morphe.patcher.extensions.InstructionExtensions.addInstruction
import app.morphe.patcher.patch.patch
import app.pebblepatches.patches.shared.Constants.COMPATIBILITY_UDISC

private const val EXTENSION_CLASS = "Lapp/pebblepatches/extension/udisc/PebbleBridge;"

@Suppress("unused")
val pebbleSupportPatch = patch(
    name = "Pebble support",
    description = "Adds scoring on Pebble smartwatches. Requires the UDisc Pebble watchapp and the Pebble phone app.",
    default = true,
) {
    compatibleWith(COMPATIBILITY_UDISC)

    extendWith("extensions/udisc.mpe")

    execute {
        UDiscApplicationOnCreateFingerprint.method.addInstruction(
            0,
            "invoke-static { p0 }, $EXTENSION_CLASS->onApplicationCreate(Landroid/content/Context;)V",
        )
    }
}
