package me.magnum.melonds

import android.net.Uri
import me.magnum.melonds.common.camera.DSiCameraSource
import me.magnum.melonds.domain.model.Cheat
import me.magnum.melonds.domain.model.EmulatorConfiguration
import me.magnum.melonds.domain.model.Input
import me.magnum.melonds.domain.model.retroachievements.RASimpleAchievement
import me.magnum.melonds.domain.model.retroachievements.RASimpleLeaderboard
import me.magnum.melonds.domain.model.retroachievements.RASimpleRuntimeAchievement
import me.magnum.melonds.ui.emulator.render.FrameRenderCallback
import me.magnum.melonds.ui.emulator.rewind.model.RewindSaveState
import me.magnum.melonds.ui.emulator.rewind.model.RewindWindow
import java.nio.ByteBuffer

object MelonEmulator {
    enum class LoadResult(val isTerminal: Boolean) {
        SUCCESS(false),
        SUCCESS_GBA_FAILED(false),
        NDS_FAILED(true),
        BIOS_FAILED(true)
    }

    enum class FirmwareLoadResult {
        SUCCESS,
        BIOS9_MISSING,
        BIOS9_BAD,
        BIOS7_MISSING,
        BIOS7_BAD,
        FIRMWARE_MISSING,
        FIRMWARE_BAD,
        FIRMWARE_NOT_BOOTABLE,
        DSI_BIOS9_MISSING,
        DSI_BIOS9_BAD,
        DSI_BIOS7_MISSING,
        DSI_BIOS7_BAD,
        DSI_NAND_MISSING,
        DSI_NAND_BAD
    }

    enum class GbaSlotType {
        NONE,
        GBA_ROM,
        RUMBLE_PAK,
        MEMORY_EXPANSION,
    }

	external fun setupEmulator(
        emulatorConfiguration: EmulatorConfiguration,
        dsiCameraSource: DSiCameraSource?,
        screenshotBuffer: ByteBuffer,
    )

    external fun setHorizonWide(enabled: Boolean)

    /** See [me.magnum.melonds.profiles.Widescreen]. Without [values] the game keeps its own view. */
    external fun setWidescreen(values: IntArray, shape: Float)

    external fun getWidescreenState(): Int

    /** Shows more of the 3D world beside the picture in any game. Needs the OpenGL renderer. */
    external fun setWideWorld(enabled: Boolean)

    external fun getWideWorldState(): Int

    /** Draws textures without their coarse pixels, by a value of [me.magnum.melonds.profiles.Field.textures]. Needs the OpenGL renderer. */
    external fun setTextures(style: Int)

    /** Darkens the places where surfaces of the 3D world meet, by a value of [me.magnum.melonds.profiles.Field.shadows]. Needs the OpenGL renderer. */
    external fun setShadows(strength: Int)

    /** Puts a thin light on the edges of things in the 3D world, by a value of [me.magnum.melonds.profiles.Field.rim]. Needs the OpenGL renderer. */
    external fun setRimLight(strength: Int)

    /** Puts a sun over the 3D world, so that things throw shadows, by a value of [me.magnum.melonds.profiles.Field.sun]. Needs the OpenGL renderer. */
    external fun setSunShadows(strength: Int)

    /** Draws the letters of the game again without stairs, by a value of [me.magnum.melonds.profiles.Field.letters]. Needs the OpenGL renderer at 2× or more. */
    external fun setLetters(style: Int)

    /** How many letters the app has found in the file of the game, or -1 while it is still looking, right after the start. */
    external fun getKnownLetters(): Int

    /** How many letters on the two screens are drawn again right now. */
    external fun getDrawnLetters(): Int

    /** Whether some letters still look as in the game, only because the app has not drawn them yet. */
    external fun hasUnfinishedLetters(): Boolean

    /** How many textures the last frame had to show as they were, because the better ones are still being drawn. */
    external fun getMissingTextures(): Int

    /** Why the graphics chip refused a part of the picture that the DS does not have, such as a kind of light. Says it only once. */
    external fun takeShaderProblem(): String?

    external fun setupCheats(cheats: Array<Cheat>)

    external fun setupAchievements(achievements: Array<RASimpleAchievement>, leaderboards: Array<RASimpleLeaderboard>, richPresenceScript: String?)

    external fun unloadRetroAchievementsData()

    external fun getRichPresenceStatus(): String?

    external fun getRuntimeAchievements(): Array<RASimpleRuntimeAchievement>

	fun loadRom(romUri: Uri, sramUri: Uri, gbaSlotType: GbaSlotType, gbaRomUri: Uri?, gbaSramUri: Uri?): LoadResult {
        val loadResult = loadRomInternal(romUri.toString(), sramUri.toString(), gbaSlotType.ordinal, gbaRomUri?.toString(), gbaSramUri?.toString())
        return when (loadResult) {
            0 -> LoadResult.SUCCESS
            1 -> LoadResult.SUCCESS_GBA_FAILED
            2 -> LoadResult.NDS_FAILED
            3 -> LoadResult.BIOS_FAILED
            else -> throw RuntimeException("Unknown load result")
        }
    }

    fun bootFirmware(): FirmwareLoadResult {
        val loadResult = bootFirmwareInternal()
        return FirmwareLoadResult.entries[loadResult]
    }

    private external fun loadRomInternal(romPath: String, sramPath: String, gbaSlotType: Int, gbaRomPath: String?, gbaSramPath: String?): Int

    private external fun bootFirmwareInternal(): Int

    /** With a [state] the game goes on from there. False if that failed, and it starts from the beginning. */
    fun startEmulation(state: Uri?): Boolean {
        return startEmulationInternal(state?.toString())
    }

    private external fun startEmulationInternal(state: String?): Boolean

    external fun presentFrame(deadlineNs: Long, frameRenderCallback: FrameRenderCallback)

	external fun getFPS(): Float

    /** The frames of normal play so far. The upper half counts what came in between, pauses and fast forward. */
    external fun getPlayed(): Long

	external fun pauseEmulation()

	external fun resumeEmulation()

    external fun resetEmulation()

    /** Lets a paused game draw some frames, so that a changed setting or a picture for a state shows up. */
    external fun drawWhilePaused(frames: Int)

	external fun stopEmulation()

    fun saveState(path: Uri): Boolean {
        return saveStateInternal(path.toString())
    }

    private external fun saveStateInternal(path: String): Boolean

    /** Writes the save files of a paused game now. They usually follow two seconds after the game has saved. */
    external fun writeSaveFiles()

    fun loadState(path: Uri): Boolean {
        return loadStateInternal(path.toString())
    }

    private external fun loadStateInternal(path: String): Boolean

    enum class StateFit {
        /** Damaged, or from another game, console, GBA slot or version of the core. */
        NONE,
        SAME_SAVE,
        /** Loading it would replace what is in the save file. */
        OTHER_SAVE,
    }

    /** Compares a state with a game that is loaded and has not started yet. */
    fun compareState(path: Uri): StateFit {
        return StateFit.entries[compareStateInternal(path.toString())]
    }

    private external fun compareStateInternal(path: String): Int

    external fun loadRewindState(rewindSaveState: RewindSaveState): Boolean

    external fun getRewindWindow(): RewindWindow

	external fun onScreenTouch(x: Int, y: Int)

	external fun onScreenRelease()

	fun onInputDown(input: Input) {
        onKeyPress(input.keyCode)
    }

	fun onInputUp(input: Input) {
        onKeyRelease(input.keyCode)
    }

    private external fun onKeyPress(key: Int)

    private external fun onKeyRelease(key: Int)

    external fun takeScreenshot(): Boolean

    external fun setFastForwardEnabled(enabled: Boolean)

    external fun setMicrophoneEnabled(enabled: Boolean)

    external fun updateEmulatorConfiguration(emulatorConfiguration: EmulatorConfiguration)
}