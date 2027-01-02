package me.magnum.melonds

import android.graphics.Bitmap
import android.util.Log
import androidx.test.ext.junit.runners.AndroidJUnit4
import kotlinx.coroutines.runBlocking
import me.magnum.melonds.profiles.GameColor
import me.magnum.melonds.ui.menu.Glass
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith

@RunWith(AndroidJUnit4::class)
class GlassTest {
    @Test
    fun everyPictureBecomesGlass() = runBlocking {
        for ((width, height) in listOf(1280 to 960, 1280 to 720, 360 to 270, 256 to 192, 90 to 400, 4000 to 100, 1 to 1)) {
            // Dark on the left, and white on the right.
            val picture = Bitmap.createBitmap(IntArray(width * height) { if (it % width < width / 2) 0xff203048.toInt() else -1 }, width, height, Bitmap.Config.ARGB_8888)
            val began = System.nanoTime()
            val glass = Glass.of(picture)
            Log.i("GlassTest", "$width x $height took ${(System.nanoTime() - began) / 100000 / 10.0} ms")
            assertEquals(180, glass.height)
            assertEquals((180 * width / height).coerceIn(1, 540), glass.width)
            val left = GameColor.luminance(glass.getPixel(0, 90))
            val right = GameColor.luminance(glass.getPixel(glass.width - 1, 90))
            assertTrue("$width x $height: $left and $right", right <= Glass.MOST_LIGHT + .002 && (width == 1 || right > 2 * left))
        }
    }
}
