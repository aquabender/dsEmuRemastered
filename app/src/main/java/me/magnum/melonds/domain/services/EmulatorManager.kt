package me.magnum.melonds.domain.services

import android.net.Uri
import kotlinx.coroutines.flow.Flow
import me.magnum.melonds.MelonEmulator
import me.magnum.melonds.domain.model.Cheat
import me.magnum.melonds.domain.model.ConsoleType
import me.magnum.melonds.domain.model.emulator.EmulatorEvent
import me.magnum.melonds.domain.model.emulator.FirmwareLaunchResult
import me.magnum.melonds.domain.model.emulator.RomLaunchResult
import me.magnum.melonds.domain.model.retroachievements.GameAchievementData
import me.magnum.melonds.domain.model.retroachievements.RAEvent
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.profiles.GraphicsChoice
import me.magnum.melonds.ui.emulator.rewind.model.RewindSaveState
import me.magnum.melonds.ui.emulator.rewind.model.RewindWindow
import java.util.Date

interface EmulatorManager {

    val emulatorEvents: Flow<EmulatorEvent>

    /** Puts the game and its save file into the emulator. [startRom] has to follow. */
    suspend fun loadRom(rom: Rom, cheats: List<Cheat>): RomLaunchResult

    /** What a state has to do with the game that [loadRom] has just loaded. */
    suspend fun compareState(saveStateFileUri: Uri): MelonEmulator.StateFit

    /** When the save file of [rom] was last written, or null if there is nothing in it. */
    suspend fun getSaveFileDate(rom: Rom): Date?

    /** With a state the game goes on from there. False if that failed, and it starts from the beginning. */
    suspend fun startRom(saveStateFileUri: Uri?): Boolean

    suspend fun loadFirmware(consoleType: ConsoleType): FirmwareLaunchResult

    suspend fun updateRomEmulatorConfiguration(rom: Rom, graphics: GraphicsChoice)

    suspend fun updateFirmwareEmulatorConfiguration(consoleType: ConsoleType)

    suspend fun getRewindWindow(): RewindWindow

    fun getFps(): Float

    suspend fun pauseEmulator()

    suspend fun resumeEmulator()

    suspend fun resetEmulator()

    /** Lets a paused game draw some frames. Does nothing while it runs. */
    fun drawWhilePaused(frames: Int)

    suspend fun updateCheats(cheats: List<Cheat>)
    suspend fun setupRetroAchievements(achievementData: GameAchievementData)
    fun unloadRetroAchievementsData()

    suspend fun loadRewindState(rewindSaveState: RewindSaveState): Boolean

    suspend fun saveState(saveStateFileUri: Uri): Boolean

    /** Writes the save files now. Android can end the app before the emulator does it by itself. */
    suspend fun writeSaveFiles()

    suspend fun loadState(saveStateFileUri: Uri): Boolean

    suspend fun takeScreenshot(): Boolean

    /** Does nothing if there is no game. */
    fun stopEmulator()

    fun cleanEmulator()

    fun observeRetroAchievementEvents(): Flow<RAEvent>
}