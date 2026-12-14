package app.pebblepatches.patches.udisc

import app.morphe.patcher.Fingerprint

// The Application class is declared in the manifest, so its name survives obfuscation.
internal object UDiscApplicationOnCreateFingerprint : Fingerprint(
    definingClass = "Lcom/udisc/android/application/UDiscApplication;",
    name = "onCreate",
    returnType = "V",
    parameters = listOf(),
)
