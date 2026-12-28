package me.magnum.melonds.ui.emulator.model

import android.content.Intent
import android.net.Uri
import androidx.core.net.toUri
import androidx.lifecycle.SavedStateHandle
import me.magnum.melonds.domain.model.ConsoleType
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.extensions.parcelable
import me.magnum.melonds.parcelables.RomParcelable
import me.magnum.melonds.ui.emulator.EmulatorActivity

sealed class LaunchArgs {
    /** [start] is where the game starts this time, see [EmulatorActivity.KEY_START]. */
    data class RomObject(val rom: Rom, val start: Int? = null) : LaunchArgs()
    data class RomUri(val uri: Uri) : LaunchArgs()
    data class RomPath(val path: String) : LaunchArgs()
    data class Firmware(val consoleType: ConsoleType) : LaunchArgs()

    /** Android can end the app while it is in the background. What comes back later is what [fromSavedStateHandle] finds. */
    fun store(savedStateHandle: SavedStateHandle) {
        listOf(
            EmulatorActivity.KEY_BOOT_FIRMWARE_ONLY,
            EmulatorActivity.KEY_BOOT_FIRMWARE_CONSOLE,
            EmulatorActivity.KEY_ROM,
            EmulatorActivity.KEY_START,
            EmulatorActivity.KEY_URI,
            EmulatorActivity.KEY_PATH,
        ).forEach { savedStateHandle.remove<Any>(it) }

        when (this) {
            is RomObject -> {
                savedStateHandle[EmulatorActivity.KEY_ROM] = RomParcelable(rom)
                if (start != null) savedStateHandle[EmulatorActivity.KEY_START] = start
            }
            is RomUri -> savedStateHandle[EmulatorActivity.KEY_URI] = uri
            is RomPath -> savedStateHandle[EmulatorActivity.KEY_PATH] = path
            is Firmware -> {
                savedStateHandle[EmulatorActivity.KEY_BOOT_FIRMWARE_ONLY] = true
                savedStateHandle[EmulatorActivity.KEY_BOOT_FIRMWARE_CONSOLE] = consoleType.ordinal
            }
        }
    }

    companion object {
        fun fromSavedStateHandle(savedStateHandle: SavedStateHandle): LaunchArgs? {
            return if (savedStateHandle.get<Boolean>(EmulatorActivity.KEY_BOOT_FIRMWARE_ONLY) == true) {
                val consoleTypeParameter = savedStateHandle.get<Int>(EmulatorActivity.KEY_BOOT_FIRMWARE_CONSOLE)
                if (consoleTypeParameter != null) {
                    val firmwareConsoleType = ConsoleType.entries[consoleTypeParameter]
                    Firmware(firmwareConsoleType)
                } else {
                    null
                }
            } else {
                val romParcelable = savedStateHandle.get<RomParcelable>(EmulatorActivity.KEY_ROM)
                if (romParcelable != null) {
                    RomObject(romParcelable.rom, savedStateHandle.get<Any>(EmulatorActivity.KEY_START) as? Int)
                } else {
                    val uri = when (val uriEntry = savedStateHandle.get<Any>(EmulatorActivity.KEY_URI)) {
                        is String -> uriEntry.toUri()
                        is Uri -> uriEntry
                        else -> null
                    }

                    if (uri != null) {
                        RomUri(uri)
                    } else {
                        val path = savedStateHandle.get<String>(EmulatorActivity.KEY_PATH)
                        if (path != null) {
                            RomPath(path)
                        } else {
                            null
                        }
                    }
                }
            }
        }

        fun fromIntent(intent: Intent): LaunchArgs? {
            val extras = intent.extras
            val bootFirmwareOnly = extras?.getBoolean(EmulatorActivity.KEY_BOOT_FIRMWARE_ONLY) ?: false

            return if (bootFirmwareOnly) {
                val consoleTypeParameter = extras.getInt(EmulatorActivity.KEY_BOOT_FIRMWARE_CONSOLE, -1)
                if (consoleTypeParameter == -1) {
                    null
                } else {
                    val firmwareConsoleType = ConsoleType.entries[consoleTypeParameter]
                    Firmware(firmwareConsoleType)
                }
            } else {
                val romParcelable = extras?.parcelable<RomParcelable>(EmulatorActivity.KEY_ROM)

                when {
                    romParcelable?.rom != null -> RomObject(
                        romParcelable.rom,
                        if (extras.containsKey(EmulatorActivity.KEY_START)) extras.getInt(EmulatorActivity.KEY_START) else null,
                    )
                    intent.data != null -> RomUri(intent.data!!)
                    extras?.containsKey(EmulatorActivity.KEY_PATH) == true -> {
                        val romPath = extras.getString(EmulatorActivity.KEY_PATH)!!
                        RomPath(romPath)
                    }
                    extras?.containsKey(EmulatorActivity.KEY_URI) == true -> {
                        @Suppress("DEPRECATION")
                        val uri = when (val uriEntry = extras.get(EmulatorActivity.KEY_URI)) {
                            is String -> uriEntry.toUri()
                            is Uri -> uriEntry
                            else -> null
                        }

                        uri?.let { RomUri(it) }
                    }
                    else -> null
                }
            }
        }
    }
}