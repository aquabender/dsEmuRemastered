package me.magnum.melonds.impl

import android.content.Context
import android.graphics.Bitmap
import android.net.Uri
import android.os.ParcelFileDescriptor.AutoCloseOutputStream
import androidx.core.net.toUri
import androidx.documentfile.provider.DocumentFile
import me.magnum.melonds.common.uridelegates.UriHandler
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.domain.model.SaveStateSlot
import me.magnum.melonds.domain.repositories.SaveStatesRepository
import me.magnum.melonds.domain.repositories.SettingsRepository
import me.magnum.melonds.extensions.nameWithoutExtension
import me.magnum.melonds.ui.emulator.exceptions.SaveSlotLoadException
import java.io.File
import java.io.IOException
import java.io.RandomAccessFile
import java.util.*

class FileSystemSaveStatesRepository(
    private val context: Context,
    private val settingsRepository: SettingsRepository,
    private val saveStateScreenshotProvider: SaveStateScreenshotProvider,
    private val uriHandler: UriHandler
) : SaveStatesRepository {

    private val names = context.getSharedPreferences("state_names", Context.MODE_PRIVATE)

    private fun nameKey(rom: Rom, slot: SaveStateSlot) = "${rom.uri.hashCode()}-${slot.slot}"

    override fun setRomSaveStateName(rom: Rom, saveState: SaveStateSlot, name: String?) =
        names.edit().putString(nameKey(rom, saveState), name).apply()

    override fun getRomSaveStates(rom: Rom): List<SaveStateSlot> {
        val saveStateDirectoryDocument = getSaveStateDirectoryDocument(rom) ?: return emptyList()
        val romFileName = getRomFileNameWithoutExtension(rom) ?: return emptyList()

        val saveStateSlots = Array(SaveStateSlot.LEFT_OFF_SLOT + 1) {
            SaveStateSlot(it, false, null, null)
        }
        val fileNameRegex = "${Regex.escape(romFileName)}\\.ml[0-9]".toRegex()
        saveStateDirectoryDocument.listFiles().forEach {
            val fileName = it.name
            if (fileName?.matches(fileNameRegex) == true) {
                val slotNumber = fileName.last().digitToInt()
                val slot = SaveStateSlot(slotNumber, true, Date(it.lastModified()), null)
                val screenshotUri = saveStateScreenshotProvider.getRomSaveStateScreenshotUri(rom, slot)
                saveStateSlots[slotNumber] = slot.copy(screenshot = screenshotUri, name = names.getString(nameKey(rom, slot), null))
            }
        }
        if (getWaitingState(rom, SaveStateSlot.LEFT_OFF_SLOT) != null) {
            saveStateSlots[SaveStateSlot.LEFT_OFF_SLOT] = getRomLeftOffSlot(rom)
        }

        return saveStateSlots.toList()
    }

    override fun getRomQuickSaveStateSlot(rom: Rom) = getRomSlot(rom, SaveStateSlot.QUICK_SAVE_SLOT)

    override fun getRomLeftOffSlot(rom: Rom) = getRomSlot(rom, SaveStateSlot.LEFT_OFF_SLOT)

    private fun getRomSlot(rom: Rom, number: Int): SaveStateSlot {
        val date = getWaitingState(rom, number)?.lastModified() ?: getRomSaveStateDocument(rom, number)?.lastModified()
        val slot = SaveStateSlot(number, date != null, date?.let(::Date), null)
        val screenshotUri = saveStateScreenshotProvider.getRomSaveStateScreenshotUri(rom, slot)
        return slot.copy(screenshot = screenshotUri)
    }

    override fun getRomSaveStateUri(rom: Rom, saveState: SaveStateSlot): Uri {
        val waiting = synchronized(waitingStates) {
            getWaitingState(rom, saveState.slot)?.also { isWaitingStateInUse = true }
        }
        return waiting?.toUri() ?: getRomSaveStateFolderUri(rom, saveState.slot)
    }

    private fun getRomSaveStateFolderUri(rom: Rom, slot: Int): Uri {
        val saveStateDirectoryDocument = getSaveStateDirectoryDocument(rom) ?: throw SaveSlotLoadException("Could not create parent directory document")

        val romFileName = getRomFileNameWithoutExtension(rom) ?: throw SaveSlotLoadException("Could not determine ROM file name")
        val saveStateName = "$romFileName.ml$slot"
        val saveStateFile = saveStateDirectoryDocument.findFile(saveStateName)

        val uri = if (saveStateFile != null) {
            saveStateFile.uri
        } else {
            saveStateDirectoryDocument.createFile("*/*", saveStateName)?.uri ?: throw SaveSlotLoadException("Could not create save state file")
        }

        return uri
    }

    // The user chooses the folder of the states. It can be slow, and a file there is cut off while it is being replaced.
    // So the state where a game was left is first written to the app's own storage. It waits there until it is complete
    // in the folder, and as long as it does, it is the one that counts.

    private val waitingStates = File(context.noBackupFilesDir, "left_off")

    /** Somebody has asked where a waiting state is since its delivery began, and may be about to read it. */
    private var isWaitingStateInUse = false

    private fun getWaitingFile(rom: Rom) = File(waitingStates, "${rom.uri.hashCode()}.state")

    private fun getWaitingState(rom: Rom, slot: Int) = getWaitingFile(rom).takeIf { slot == SaveStateSlot.LEFT_OFF_SLOT && it.isFile }

    override suspend fun saveRomLeftOffState(rom: Rom, save: suspend (Uri) -> Boolean): Boolean {
        val unfinished = File(waitingStates, "unfinished")
        try {
            waitingStates.mkdirs()
            if (!save(unfinished.toUri())) return false
            RandomAccessFile(unfinished, "rw").use { it.fd.sync() }
            return unfinished.renameTo(getWaitingFile(rom))
        } catch (_: IOException) {
            return false
        } finally {
            unfinished.delete()
        }
    }

    override fun deliverRomLeftOffState(rom: Rom) {
        val state = getWaitingState(rom, SaveStateSlot.LEFT_OFF_SLOT) ?: return
        synchronized(waitingStates) { isWaitingStateInUse = false }
        val target = context.contentResolver.openFileDescriptor(getRomSaveStateFolderUri(rom, SaveStateSlot.LEFT_OFF_SLOT), "wt")
        AutoCloseOutputStream(target).use { output ->
            state.inputStream().use { it.copyTo(output, 1 shl 20) }
            output.fd.sync()
        }
        // If the folder is full or gone, this line is not reached. The state can wait, and the next one replaces it.
        synchronized(waitingStates) { if (!isWaitingStateInUse) state.delete() }
    }

    override fun setRomSaveStateScreenshot(rom: Rom, saveState: SaveStateSlot, screenshot: Bitmap) {
        saveStateScreenshotProvider.saveRomSaveStateScreenshot(rom, saveState, screenshot)
    }

    override fun setRomSaveStateScene(rom: Rom, saveState: SaveStateSlot, scene: Bitmap) {
        scene.storeAt(saveStateScreenshotProvider.getSceneFile(rom, saveState))
    }

    override fun deleteRomSaveStateScreenshot(rom: Rom, saveState: SaveStateSlot) {
        saveStateScreenshotProvider.deleteRomSaveStateScreenshot(rom, saveState)
    }

    override fun deleteRomSaveState(rom: Rom, saveState: SaveStateSlot) {
        if (!saveState.exists) {
            return
        }
        getWaitingState(rom, saveState.slot)?.delete()

        val saveStateDirectoryDocument = getSaveStateDirectoryDocument(rom) ?: throw SaveSlotLoadException("Could not create parent directory document")
        val romFileName = getRomFileNameWithoutExtension(rom) ?: throw SaveSlotLoadException("Could not determine ROM file name")

        val saveStateName = "$romFileName.ml${saveState.slot}"
        val saveStateFile = saveStateDirectoryDocument.findFile(saveStateName)

        saveStateFile?.delete()
        saveStateScreenshotProvider.deleteRomSaveStateScreenshot(rom, saveState)
        setRomSaveStateName(rom, saveState, null)
    }

    private fun getRomSaveStateDocument(rom: Rom, slot: Int): DocumentFile? {
        val saveStateDirectoryDocument = getSaveStateDirectoryDocument(rom) ?: return null
        val romFileName = getRomFileNameWithoutExtension(rom) ?: return null

        return saveStateDirectoryDocument.findFile("$romFileName.ml$slot")
    }

    private fun getSaveStateDirectoryDocument(rom: Rom): DocumentFile? {
        val saveStateDirectoryUri = settingsRepository.getSaveStateDirectory(rom) ?: return null
        return uriHandler.getUriTreeDocument(saveStateDirectoryUri)
    }

    private fun getRomFileNameWithoutExtension(rom: Rom): String? {
        val romDocument = uriHandler.getUriDocument(rom.uri)
        return romDocument?.nameWithoutExtension
    }
}