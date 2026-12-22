package app.pebblepatches.patches.shared.gms

import app.morphe.patcher.Fingerprint
import app.morphe.patcher.StringComparisonType
import app.morphe.patcher.checkCast
import app.morphe.patcher.extensions.InstructionExtensions.addInstructions
import app.morphe.patcher.extensions.InstructionExtensions.addInstructionsWithLabels
import app.morphe.patcher.extensions.InstructionExtensions.getInstruction
import app.morphe.patcher.methodCall
import app.morphe.patcher.patch.mutableClassDefBy
import app.morphe.patcher.patch.patch
import app.morphe.patcher.string
import app.morphe.patcher.util.smali.ExternalLabel
import com.android.tools.smali.dexlib2.Opcode
import com.android.tools.smali.dexlib2.iface.instruction.OneRegisterInstruction
import com.android.tools.smali.dexlib2.iface.instruction.TwoRegisterInstruction
import java.util.logging.Logger

private const val MAP_STYLE_OPTIONS = "Lcom/google/android/gms/maps/model/MapStyleOptions;"
private const val MAP_STYLE_CACHE = "Lapp/pebblepatches/extension/shared/MapStyleCache;"
private const val MAP_STYLE_FILTER = "Lapp/pebblepatches/extension/shared/MapStyleFilter;"

/**
 * Google's Compose Maps library (com.google.maps.android.compose) MapProperties data class. Its class
 * name is obfuscated, but its toString() text is kept.
 */
private object MapPropertiesClassFingerprint : Fingerprint(
    filters = listOf(string("MapProperties(isBuildingEnabled=", StringComparisonType.STARTS_WITH)),
)

/**
 * The Compose Maps property updater with GoogleMap.setMapStyle inlined: it casts the new value to
 * MapStyleOptions, sends it to IGoogleMapDelegate.setMapStyle over binder and recycles the reply Parcel.
 */
private object SetMapStyleFingerprint : Fingerprint(
    filters = listOf(
        checkCast(MAP_STYLE_OPTIONS),
        methodCall(smali = "Landroid/os/Parcel;->recycle()V"),
    ),
)

/**
 * Stops apps that use Compose Maps from restyling the map with the same style over and over.
 *
 * MicroG-RE's Mapbox renderer reloads the whole style on every setMapStyle, and that reload can crash
 * natively (SIGSEGV in libmapbox-gl.so) on a map that has markers
 * (https://github.com/MorpheApp/MicroG-RE/issues/440). MapStyleOptions has no equals(), and apps often
 * build a new instance on every recomposition, so Compose Maps calls setMapStyle again each time. Every
 * MapProperties constructor passes its style through MapStyleCache, which returns the earlier instance
 * for identical style JSON, so the app keeps its style and setMapStyle only runs on a real change.
 *
 * That still leaves one setMapStyle per map, which can crash too, so on affected GmsCore versions
 * MapStyleFilter skips setMapStyle and maps keep GmsCore's default style. The version range is set in
 * MapStyleFilter.
 *
 * @param extension The extension that contains the `app.pebblepatches.extension.shared` classes.
 */
internal fun mapsComposeStylePatch(extension: String) = patch {
    extendWith(extension)

    execute {
        val propertiesClass = MapPropertiesClassFingerprint.originalClassDefOrNull?.let { mutableClassDefBy(it) }
        if (propertiesClass == null) {
            Logger.getLogger(this::class.java.name).warning("Compose Maps MapProperties not found; map styles unchanged")
        }

        propertiesClass?.methods?.filter { it.name == "<init>" }?.forEach { constructor ->
            val styleIndex = constructor.parameterTypes.indexOfFirst { it.toString() == MAP_STYLE_OPTIONS }
            if (styleIndex < 0) return@forEach
            // p0 is `this`; wide parameters (J, D) take two registers.
            val register = 1 + constructor.parameterTypes.take(styleIndex).sumOf {
                if (it.toString() == "J" || it.toString() == "D") 2 else 1
            }
            constructor.addInstructions(
                0,
                """
                    invoke-static { p$register }, $MAP_STYLE_CACHE->intern(Ljava/lang/Object;)Ljava/lang/Object;
                    move-result-object p$register
                    check-cast p$register, $MAP_STYLE_OPTIONS
                """,
            )
        }

        val setMapStyle = SetMapStyleFingerprint.matchOrNull()
        if (setMapStyle == null) {
            Logger.getLogger(this::class.java.name).warning("Compose Maps setMapStyle not found; map styles kept")
            return@execute
        }
        val method = setMapStyle.method
        val castIndex = setMapStyle.instructionMatches[0].index
        val recycleIndex = setMapStyle.instructionMatches[1].index
        val styleRegister = method.getInstruction<OneRegisterInstruction>(castIndex).registerA

        // Inlined GoogleMap.setMapStyle: iget-object vDelegate, vMap, GoogleMap.delegate; then the Parcel
        // is created into a register that is unused until then.
        val delegateIndex = (castIndex + 1 until recycleIndex).first {
            method.getInstruction(it).opcode == Opcode.IGET_OBJECT
        }
        val mapRegister = method.getInstruction<TwoRegisterInstruction>(delegateIndex).registerB
        val parcelIndex = (delegateIndex + 1 until recycleIndex).first {
            method.getInstruction(it).opcode == Opcode.MOVE_RESULT_OBJECT
        }
        val freeRegister = method.getInstruction<OneRegisterInstruction>(parcelIndex).registerA
        check(freeRegister != styleRegister && freeRegister != mapRegister) { "No free register for setMapStyle hook" }

        method.addInstructionsWithLabels(
            delegateIndex,
            """
                invoke-static { v$mapRegister, v$styleRegister }, $MAP_STYLE_FILTER->shouldSetMapStyle(Ljava/lang/Object;Ljava/lang/Object;)Z
                move-result v$freeRegister
                if-eqz v$freeRegister, :skip_set_map_style
            """,
            ExternalLabel("skip_set_map_style", method.getInstruction(recycleIndex + 1)),
        )
    }
}
