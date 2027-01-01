package me.magnum.melonds

import me.magnum.melonds.profiles.GameColor
import me.magnum.melonds.ui.emulator.render.SceneCamera
import me.magnum.melonds.ui.menu.Glass
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class LookTest {
    private val colors = listOf(0, 64, 128, 192, 255).let { steps ->
        steps.flatMap { r -> steps.flatMap { g -> steps.map { b -> 0xff shl 24 or (r shl 16) or (g shl 8) or b } } }
    }

    private fun contrast(one: Int, other: Int): Double {
        val (dark, light) = listOf(one, other).map(GameColor::luminance).sorted()
        return (light + .05) / (dark + .05)
    }

    @Test
    fun textIsEasyToReadOnEveryColorOfAGame() {
        for (color in colors) {
            val name = Integer.toHexString(color)
            assertTrue("tint of $name", contrast(GameColor.tint(color), 0xff171a21.toInt()) >= 10)
            GameColor.fill(color).let { assertTrue("fill of $name", contrast(it, GameColor.on(it)) >= 4.5) }
            assertTrue("glow of $name", contrast(GameColor.glow(color), 0xff1f232c.toInt()) >= 6)
        }
    }

    @Test
    fun theColorOfAGameIsThatOfMostColorfulPixels() {
        val red = 0xffd01818.toInt()
        val green = 0xff20a040.toInt()
        fun icon(vararg parts: Pair<Int, Int>) = parts.flatMap { (color, count) -> List(count) { color } }.toIntArray()
        assertEquals(red, GameColor.of(icon(red to 300, green to 200, 0xffffffff.toInt() to 400, 0xff000000.toInt() to 124)))
        // What cannot be seen does not count, and neither does gray.
        assertEquals(green, GameColor.of(icon(0x00d01818 to 900, green to 124)))
        assertNull(GameColor.of(icon(0xff808080.toInt() to 1000, 0xffffffff.toInt() to 24)))
    }

    @Test
    fun theGlassIsDarkBehindEveryPicture() {
        val picture = IntArray(48 * 36) { if (it % 7 == 0 || it > 900) 0xffffffff.toInt() else 0xff10a0e0.toInt() }
        val glass = Glass.darken(Glass.blur(picture, 48, 36))
        // Light text on a card in front of it.
        val most = glass.maxOf { GameColor.luminance(GameColor.mix(it, 0xffffffff.toInt(), .11)) }
        assertTrue("$most", 1.05 / (most + .05) >= 6)
        assertTrue("$most", (GameColor.luminance(0xffccd1dc.toInt()) + .05) / (most + .05) >= 4.5)
    }

    @Test
    fun blurringKeepsAnEvenPictureAndSpreadsALine() {
        val even = IntArray(20 * 10) { 0xff336699.toInt() }
        assertTrue(Glass.blur(even, 20, 10).contentEquals(even))
        val line = IntArray(20 * 10) { if (it % 20 == 10) 0xffffffff.toInt() else 0xff000000.toInt() }
        val row = Glass.blur(line, 20, 10).slice(100 until 120).map { it and 255 }
        assertEquals(row[9], row[11])
        assertTrue("$row", row[10] in 30..90 && row[10] >= row[9] && row[9] > row[7] && row[3] == 0)
    }

    @Test
    fun aSceneHasMoreColorsThanAMap() {
        val scene = IntArray(256 * 192) { 0xff shl 24 or (it * 2654435761L).toInt().ushr(8) }
        val map = IntArray(256 * 192) { if (it % 9 == 0) 0xff203040.toInt() else 0xfff0e0c0.toInt() }
        assertEquals(2, SceneCamera.variety(map))
        assertTrue(SceneCamera.variety(scene) > 1000)
    }
}
