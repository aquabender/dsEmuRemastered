package me.magnum.melonds

import me.magnum.melonds.profiles.CartInfo
import me.magnum.melonds.profiles.Field
import me.magnum.melonds.profiles.GameKey
import me.magnum.melonds.profiles.GameProfile
import me.magnum.melonds.ui.menu.MenuCursor
import me.magnum.melonds.ui.menu.splitTitle
import org.junit.Assert.*
import org.junit.Test

class MenuTest {
    private val key = GameKey("TLRE", "E", 0, "9".repeat(64))

    /** Two settings, a row with two cards of two buttons each, and a row with one button. */
    private val rows = listOf(listOf(500), listOf(500), listOf(100, 180, 400, 480), listOf(60))

    private fun MenuCursor.at() = row to place

    @Test fun cursorStaysInThePage() {
        val cursor = MenuCursor()
        assertEquals(0 to 0, cursor.at())
        cursor.vertical(-1, rows)
        assertEquals("the tabs are above the first row", -1 to 0, cursor.at())
        cursor.vertical(-1, rows)
        assertEquals(-1 to 0, cursor.at())
        repeat(9) { cursor.vertical(1, rows) }
        assertEquals(3 to 0, cursor.at())
        cursor.sideways(1, rows)
        assertEquals(3 to 0, cursor.at())
    }

    @Test fun cursorKeepsItsColumnOnTheWayDown() {
        val cursor = MenuCursor()
        val cards = listOf(listOf(100, 180, 400, 480), listOf(500), listOf(100, 400), listOf(100, 180, 400, 480))
        cursor.vertical(1, cards)
        cursor.vertical(1, cards)
        assertEquals("nobody asked for another column yet", 2 to 0, cursor.at())
        cursor.start()
        repeat(2) { cursor.sideways(1, cards) }
        assertEquals(0 to 2, cursor.at())
        cursor.vertical(1, cards)
        cursor.vertical(1, cards)
        assertEquals(2 to 1, cursor.at())
        cursor.vertical(1, cards)
        assertEquals(3 to 2, cursor.at())
        cursor.start(onTabs = true)
        cursor.vertical(1, cards)
        assertEquals("another page starts at its first place", 0 to 0, cursor.at())
        cursor.go(0, 2, cards)
        cursor.vertical(1, cards)
        cursor.vertical(1, cards)
        assertEquals("the pad goes on where a finger was", 2 to 1, cursor.at())
    }

    @Test fun cursorSurvivesAShorterPage() {
        val cursor = MenuCursor()
        cursor.vertical(2, rows)
        repeat(3) { cursor.sideways(1, rows) }
        assertEquals(2 to 3, cursor.at())
        cursor.fit(listOf(1, 1, 2))
        assertEquals(2 to 1, cursor.at())
        cursor.fit(listOf(1))
        assertEquals(0 to 0, cursor.at())
        cursor.fit(emptyList())
        assertEquals("a page that is still loading keeps the place", 0 to 0, cursor.at())
        cursor.vertical(1, emptyList())
        cursor.sideways(1, emptyList())
        assertEquals(-1 to 0, cursor.at())
    }

    @Test
    fun `the cursor goes along with its row`() {
        val cursor = MenuCursor()
        cursor.vertical(7, List(9) { listOf(100) })
        assertEquals(7 to 0, cursor.at())
        cursor.fit(List(6) { 1 }, listOf(3))
        assertEquals("from one panel to both, the row for the panels is higher up", 3 to 0, cursor.at())
        cursor.fit(List(9) { 1 }, listOf(7))
        assertEquals(7 to 0, cursor.at())
        cursor.fit(List(9) { 1 }, listOf(0, 7, 8))
        assertEquals("rows can have the same title", 7 to 0, cursor.at())
        cursor.fit(List(4) { 1 })
        assertEquals("a row that is gone", 3 to 0, cursor.at())
    }

    private fun header(code: String, unit: Int, capacity: Int, revision: Int) = ByteArray(64).apply {
        code.encodeToByteArray().copyInto(this, 0x0C)
        "01".encodeToByteArray().copyInto(this, 0x10)
        this[0x12] = unit.toByte()
        this[0x14] = capacity.toByte()
        this[0x1E] = revision.toByte()
    }

    @Test fun cartridgeFacts() {
        fun cart(code: String, unit: Int = 0, capacity: Int = 8, revision: Int = 0) =
            requireNotNull(CartInfo.read(header(code, unit, capacity, revision).inputStream()))
        val plain = cart("ABCE", revision = 1)
        assertEquals(listOf("USA", "DS", "32 MB", "Rev 1"), plain.badges)
        assertEquals("ABCE" to "Game ID ABCE   Maker 01", plain.code to plain.id)
        assertEquals(listOf("Europe", "DS and DSi", "128 MB", "Rev 0"), cart("ABCP", unit = 2, capacity = 10).badges)
        assertEquals(listOf("Japan", "DSi", "128 KB", "Rev 255"), cart("ABCJ", unit = 3, capacity = 0, revision = 255).badges)
        assertEquals("512 KB", cart("ABCE", capacity = 2).size)
        assertEquals("1 MB", cart("ABCE", capacity = 3).size)
        // Nonsense in the header gives no facts instead of wrong ones.
        assertEquals(listOf("Rev 0"), cart("\u0001\u0002\u0003\u0004", unit = 9, capacity = 200).badges)
        // Homemade games have no code, and often no maker.
        val homemade = header("####", 0, 0, 0).also { "\u0000\u0000".encodeToByteArray().copyInto(it, 0x10) }
        assertEquals("", requireNotNull(CartInfo.read(homemade.inputStream())).id)
        assertNull(cart("\u0001\u0002\u0003\u0004").code)
        assertEquals("Maker 01", cart("####").id)
        assertNull(CartInfo.read(ByteArray(31).inputStream()))
    }

    @Test fun seriesOfATitle() {
        assertEquals("A Long Series:" to "Its Second Part", splitTitle("A Long Series: Its Second Part"))
        assertEquals("only the first colon counts", "One:" to "Two: Three", splitTitle("One: Two: Three"))
        for (title in listOf("Plain", "", "12:30", ": No name", "Ends with a colon:")) assertEquals("" to title, splitTitle(title))
    }

    @Test fun cursorAndPadNeverShareATrigger() {
        for (press in 0..3) for (pad in 0..2) for (field in listOf(Field.press, Field.pad, Field.cursor)) for (value in field.range) {
            val start = GameProfile.empty(key).with(Field.cursor, 1).with(Field.press, press).with(Field.pad, pad)
            val changed = start.with(field, value)
            assertEquals(changed, changed.validated(key))
            assertEquals("the choice itself counts", value, changed[field])
        }
        // What does not collide stays as it was.
        val free = GameProfile.empty(key).with(Field.cursor, 1).with(Field.press, 3).with(Field.pad, 2)
        assertEquals(3, free[Field.press])
        assertEquals(0, GameProfile.empty(key).with(Field.pad, 2)[Field.press])
    }

    @Test fun aProfileFileHasALimit() {
        val profile = GameProfile.empty(key).with(Field.radius, 80)
        assertEquals(profile, GameProfile.read(profile.encode().byteInputStream(), key))
        val padded = profile.encode() + " ".repeat(16384 - profile.encode().length)
        assertEquals(profile, GameProfile.read(padded.byteInputStream(), key))
        assertTrue(runCatching { GameProfile.read("$padded ".byteInputStream(), key) }.isFailure)
        assertTrue(runCatching { GameProfile.read(byteArrayOf(-1, -2, 7).inputStream(), key) }.isFailure)
        val pack = runCatching { GameProfile.read(("PK" + "x".repeat(20000)).byteInputStream(), key) }.exceptionOrNull()
        assertTrue("a pack in the wrong place gets a hint", "Packs" in pack?.message.orEmpty())
    }
}
