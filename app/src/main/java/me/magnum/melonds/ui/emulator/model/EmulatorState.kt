package me.magnum.melonds.ui.emulator.model

import me.magnum.melonds.MelonEmulator
import me.magnum.melonds.domain.model.ConsoleType
import me.magnum.melonds.domain.model.rom.Rom
import java.util.Date

sealed class EmulatorState {
    data object Uninitialized : EmulatorState()
    data class ValidatingRom(val rom: Rom) : EmulatorState()
    data object LoadingRom : EmulatorState()

    /**
     * The game was left at [left], and its save file is another one now. It was written at [saved], or has nothing in it.
     * [answer] takes whether to continue, which replaces the save file. Null leaves everything as it is and closes the game.
     * If the user has [picked] a state to start from, the only other answer is not to start.
     */
    data class SaveFileChanged(
        val left: Date?, val saved: Date?, val answer: (Boolean?) -> Unit, val picked: Boolean = false,
    ) : EmulatorState()

    /** The app crashed the last time when it went on where the game was left at [left]. [answer] is the same as above. */
    data class CrashedLastTime(val left: Date?, val answer: (Boolean?) -> Unit) : EmulatorState()
    data class ValidatingFirmware(val consoleType: ConsoleType) : EmulatorState()
    data object LoadingFirmware : EmulatorState()
    data class RunningRom(val rom: Rom) : EmulatorState()
    data class RunningFirmware(val console: ConsoleType) : EmulatorState()

    /** The game is ending. That takes a moment, because its place is saved first. */
    data object Stopping : EmulatorState()
    data object RomLoadError : EmulatorState()
    data class FirmwareLoadError(val reason: MelonEmulator.FirmwareLoadResult) : EmulatorState()
    data class RomNotFoundError(val romPath: String) : EmulatorState()

    fun isRunning() = this is RunningRom || this is RunningFirmware
}