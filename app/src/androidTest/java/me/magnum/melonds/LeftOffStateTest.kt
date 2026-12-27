package me.magnum.melonds

import android.net.Uri
import androidx.core.net.toFile
import androidx.core.net.toUri
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import com.squareup.picasso.Picasso
import kotlinx.coroutines.runBlocking
import me.magnum.melonds.common.uridelegates.CompositeUriHandler
import me.magnum.melonds.domain.model.SaveStateSlot
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.domain.model.rom.config.RomConfig
import me.magnum.melonds.domain.repositories.SettingsRepository
import me.magnum.melonds.impl.FileSystemSaveStatesRepository
import me.magnum.melonds.impl.SaveStateScreenshotProvider
import org.junit.After
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File
import java.io.IOException
import java.lang.reflect.Proxy

/** Android can end the app while it saves the state where a game was left, and the folder of the states can be gone. */
@RunWith(AndroidJUnit4::class)
class LeftOffStateTest {
    private val context = InstrumentationRegistry.getInstrumentation().targetContext
    private val folder = File(context.cacheDir, "left_off_test").apply { mkdirs() }
    private val rom = Rom("Game", "", "Game.nds", File(folder, "Game.nds").toUri(), null, RomConfig(), null, false, "")
    private val inFolder = File(folder, "Game.ml9")
    private val waiting = File(context.noBackupFilesDir, "left_off/${rom.uri.hashCode()}.state")
    private val unfinished = File(context.noBackupFilesDir, "left_off/unfinished")

    private val settings = Proxy.newProxyInstance(javaClass.classLoader, arrayOf(SettingsRepository::class.java)) { _, method, _ ->
        if (method.name == "getSaveStateDirectory") folder.toUri() else throw UnsupportedOperationException(method.name)
    } as SettingsRepository
    private val states = FileSystemSaveStatesRepository(context, settings,
        SaveStateScreenshotProvider(context, Picasso.Builder(context).build()), CompositeUriHandler(context))

    private fun save(content: String, result: Boolean = true) = runBlocking {
        states.saveRomLeftOffState(rom) { it.toFile().writeText(content); result }
    }

    /** What the next start of the game gets. */
    private fun read(): String? = states.getRomLeftOffSlot(rom).takeIf { it.exists }?.let { slot ->
        assertEquals(slot, states.getRomSaveStates(rom)[SaveStateSlot.LEFT_OFF_SLOT])
        states.getRomSaveStateUri(rom, slot).toFile().readText()
    }

    @After fun clean() {
        folder.deleteRecursively()
        waiting.delete()
        unfinished.delete()
    }

    @Test fun aCompleteStateReplacesTheOldOneInTheFolder() {
        assertNull(read())
        assertTrue(save("a long first state"))
        assertEquals("a long first state", inFolder.readText())
        assertTrue(save("the second"))
        assertEquals("the second", inFolder.readText())
        assertEquals("the second", read())
        assertFalse(waiting.exists())
        assertFalse(unfinished.exists())
    }

    @Test fun theOldStateStaysIfTheNewOneFails() {
        save("old")
        assertFalse(save("ne", result = false))
        assertEquals("old", read())
        assertFalse(runBlocking { states.saveRomLeftOffState(rom) { throw IOException("full") } })
        assertEquals("old", read())
        assertFalse(unfinished.exists())
    }

    @Test fun aStateIsNotLostOnItsWayToTheFolder() {
        save("old")
        // The app was ended while it wrote the file in the folder.
        waiting.writeText("new")
        inFolder.writeText("n")
        assertEquals("new", read())
        save("newer")
        assertEquals("newer", inFolder.readText())
        assertFalse(waiting.exists())
        // The app was ended before that, while it wrote its own file.
        unfinished.writeText("ne")
        assertEquals("newer", read())
    }

    @Test fun aStateWaitsForAFolderThatDoesNotTakeIt() {
        inFolder.mkdirs() // Nothing can be written to this name.
        assertTrue(save("first"))
        assertTrue(save("second"))
        assertEquals("second", read())
        assertTrue(waiting.exists())
        inFolder.delete()
        assertEquals("second", read())
        save("third")
        assertEquals("third", inFolder.readText())
        assertFalse(waiting.exists())
    }

    @Test fun resetForgetsBoth() {
        save("old")
        waiting.writeText("new")
        states.deleteRomSaveState(rom, states.getRomLeftOffSlot(rom))
        assertNull(read())
        assertFalse(waiting.exists())
        assertFalse(inFolder.exists())
    }

    @Test fun otherSlotsStayInTheFolder() {
        waiting.parentFile!!.mkdirs()
        waiting.writeText("left off")
        val slot = SaveStateSlot(3, false, null, null)
        states.getRomSaveStateUri(rom, slot).also { uri: Uri -> uri.toFile().writeText("three") }
        assertEquals("three", File(folder, "Game.ml3").readText())
        states.deleteRomSaveState(rom, states.getRomSaveStates(rom)[3])
        assertFalse(File(folder, "Game.ml3").exists())
        assertEquals("left off", read())
    }
}
