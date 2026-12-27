package me.magnum.melonds.domain.repositories

import android.graphics.Bitmap
import android.net.Uri
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.domain.model.SaveStateSlot

interface SaveStatesRepository {
    fun getRomSaveStates(rom: Rom): List<SaveStateSlot>
    fun getRomQuickSaveStateSlot(rom: Rom): SaveStateSlot
    fun getRomLeftOffSlot(rom: Rom): SaveStateSlot
    fun getRomSaveStateUri(rom: Rom, saveState: SaveStateSlot): Uri

    /**
     * Replaces the state where the game was left. [save] writes the new one to a file. The old one stays until that is
     * complete, because Android can end the app at any time. If this returns false, the old one is still there.
     * Otherwise the new one counts from now on, and [deliverRomLeftOffState] takes it to the other states.
     */
    suspend fun saveRomLeftOffState(rom: Rom, save: suspend (Uri) -> Boolean): Boolean

    /** The folder of the states can be slow, so the game may already be over, or even start again, while this runs. */
    fun deliverRomLeftOffState(rom: Rom)
    fun setRomSaveStateScreenshot(rom: Rom, saveState: SaveStateSlot, screenshot: Bitmap)
    fun deleteRomSaveStateScreenshot(rom: Rom, saveState: SaveStateSlot)
    fun deleteRomSaveState(rom: Rom, saveState: SaveStateSlot)
}