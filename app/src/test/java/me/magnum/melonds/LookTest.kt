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

    private val pictures = listOf<(Int) -> Int>(
        { if (it % 7 == 0 || it > 900) 0xffffffff.toInt() else 0xff10a0e0.toInt() },
        { 0xffffffff.toInt() },
        { if (it % 48 < 6) 0xffffffff.toInt() else 0xff101428.toInt() },
        { if (it % 48 < 30) 0xffffff00.toInt() else 0xff00ff00.toInt() },
    ).map { IntArray(48 * 36, it) }

    @Test
    fun theGlassIsDarkBehindEveryPicture() {
        val white = 0xffffffff.toInt()
        val soft = 0xffdce0e9.toInt()
        for (picture in pictures) {
            val glass = Glass.darken(Glass.blur(picture, 48, 36))
            val top = glass.maxBy(GameColor::luminance)
            assertTrue("top ${Integer.toHexString(top)}", contrast(top, white) >= 6 && contrast(top, soft) >= 4.5)
            // Light text on a card in front of it.
            val card = GameColor.mix(GameColor.mix(top, Glass.NIGHT, (Glass.SHADE ushr 24) / 255.0), white, .11)
            assertTrue("card ${Integer.toHexString(card)}", contrast(card, white) >= 5.5 && contrast(card, soft) >= 4.5)
        }
    }

    @Test
    fun oneStillSeesThePlaceThroughTheGlass() {
        // Somebody stands in the middle, on a bright and on a dark ground, and a white sign is in a corner.
        fun figure(ground: Int, body: Int) = IntArray(240 * 180) {
            val (x, y) = it % 240 to it / 240
            if (x in 105 until 135 && y in 60 until 120) body else if (x < 24 && y < 18) 0xffffffff.toInt() else ground
        }
        for ((ground, body) in listOf(0xffe0d8b0 to 0xff205030, 0xff203048 to 0xffb06040, 0xff60a060 to 0xff303030)) {
            val glass = Glass.darken(Glass.blur(figure(ground.toInt(), body.toInt()), 240, 180))
            val inside = glass[90 * 240 + 120]
            val around = glass[90 * 240 + 80]
            assertTrue("${Integer.toHexString(inside)} on ${Integer.toHexString(around)}", contrast(inside, around) >= 1.3)
            // Its edge is soft, but it is where it was.
            assertEquals(around, glass[90 * 240 + 95])
            assertEquals(inside, glass[90 * 240 + 113])
        }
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
