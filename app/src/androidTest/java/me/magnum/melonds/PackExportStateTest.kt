package me.magnum.melonds

import android.net.Uri
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import kotlinx.coroutines.awaitCancellation
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import me.magnum.melonds.packs.PackExport
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File
import java.io.IOException
import java.io.OutputStream

/** What the Textures tab learns about a file that is being written. */
@RunWith(AndroidJUnit4::class)
class PackExportStateTest {
    private val instrumentation = InstrumentationRegistry.getInstrumentation()
    private val file = File(instrumentation.targetContext.cacheDir, "export.zip")

    private fun start(all: Int, write: suspend (OutputStream, (Int) -> Unit) -> Int) = instrumentation.runOnMainSync {
        PackExport.start(instrumentation.targetContext, Uri.fromFile(file), all, write)
    }

    private fun wait(until: (PackExport.State) -> Boolean) = runBlocking { withTimeout(5000) { PackExport.state.first(until) } }

    @Test fun saysHowManyItHasSaved() {
        start(2) { output, progress -> output.write(1); progress(1); output.write(2); 2 }
        assertEquals("2 textures saved. Import the file under Packs to see them in the game", wait { !it.running }.news)
        assertEquals(2, file.length())
        start(3) { _, _ -> 1 }
        assertEquals("1 of 3 textures saved, as many as fit in one pack. Import the file under Packs to see them in the game", wait { !it.running }.news)
        assertEquals("The new file replaces the old one", 0, file.length())
    }

    @Test fun canBeCancelled() {
        repeat(3) {
            start(9) { _, progress -> progress(4); awaitCancellation() }
            assertEquals(9, wait { it.done == 4 }.all)
            instrumentation.runOnMainSync { PackExport.cancel() }
            assertNull(wait { !it.running }.news)
        }
    }

    @Test fun saysWhatWentWrong() {
        start(9) { _, progress -> progress(4); throw IOException("No space left on device") }
        assertEquals("Not saved: No space left on device", wait { !it.running }.news)
    }

    @Test fun writesOneFileAtATime() {
        start(9) { _, progress -> progress(4); awaitCancellation() }
        wait { it.done == 4 }
        start(5) { _, _ -> 5 }
        assertTrue(PackExport.state.value.run { running && all == 9 })
        instrumentation.runOnMainSync { PackExport.cancel() }
        assertNull(wait { !it.running }.news)
    }
}
