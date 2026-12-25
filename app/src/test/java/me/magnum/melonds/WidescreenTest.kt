package me.magnum.melonds

import me.magnum.melonds.domain.model.Rect
import me.magnum.melonds.impl.layout.ThorPanels
import me.magnum.melonds.profiles.GameKey
import me.magnum.melonds.profiles.GameProfile
import me.magnum.melonds.profiles.GraphicsChoice
import me.magnum.melonds.profiles.WidePatch
import me.magnum.melonds.profiles.Widescreen
import org.junit.Assert.*
import org.junit.Test
import java.io.File

class WidescreenTest {
    private val list = File("src/main/assets/widescreen.txt")
    private val key = GameKey("TLRE", "E", 0, "9".repeat(64))

    @Test fun aLineBecomesGroupsForBothShapes() {
        val patch = WidePatch.parse("02000010:1555>199A/1C72 02000020:1555>199A/1C72,02000022:0000>0001/0002")
        assertArrayEquals(intArrayOf(
            1, 0x02000010, 0x1555, 0x199A,
            2, 0x02000020, 0x1555, 0x199A, 0x02000022, 0, 1,
        ), patch[1]!!.numbers)
        assertEquals(1.2f, patch[1]!!.shape)
        assertEquals(0x1C72, patch[2]!!.numbers[3])
        assertEquals(2, patch[2]!!.numbers.last())
        assertEquals(4f / 3, patch[2]!!.shape)
        assertNull(patch[0])
        assertEquals(2, patch.best)
    }

    @Test fun aGameWithoutFullWidthUsesTheNarrowerShape() {
        val patch = WidePatch.parse("02000010:1555>199A")
        assertEquals(1, patch.best)
        assertSame(patch[1], patch[2])
    }

    @Test fun damagedLinesAndOtherVersionsMeanNoPatch() {
        val good = "ABCE-12EF 02000010:1555>199A/1C72"
        assertNotNull(Widescreen.find(sequenceOf("# ABCE-12EF is a comment", "", good), "ABCE-12EF"))
        for (other in listOf("ABCE-12EE", "ABCP-12EF", "ABCE-12E", "ABCE-12EF0", "")) assertNull(Widescreen.find(sequenceOf(good), other))
        for (numbers in listOf(
            "", "02000010", "02000010:1555", "02000011:1555>199A", "04000010:1555>199A", "02400000:1555>199A",
            "02000010:1555>199A/", "02000010:15555>199A", "02000010:1555>199A,", "02000010:1555>199A  02000012:1555>199A",
            "02000010:1555>199A/1C72 02000012:1555>199A",
        )) assertNull(numbers, Widescreen.find(sequenceOf("ABCE-12EF $numbers"), "ABCE-12EF"))
    }

    @Test fun everyVersionInTheListIsUniqueAndReadable() {
        val lines = list.readLines().filter { it.isNotEmpty() && !it.startsWith("#") }
        val versions = lines.map { it.substringBefore(' ') }
        assertEquals(versions, versions.distinct())
        for (line in lines) {
            assertTrue(line, line.matches(Regex("[A-Z0-9]{4}-[0-9A-F]{4} .+")))
            WidePatch.parse(line.substringAfter(' '))
        }
        assertEquals(1, versions.count { it.startsWith("TLRE-") })
        assertTrue(lines.size > 300)
    }

    @Test fun theVersionComesFromTheHeader() {
        val rom = ByteArray(0x200)
        "ABCE".encodeToByteArray().copyInto(rom, 12)
        rom[0x15E] = 0xEF.toByte()
        rom[0x15F] = 0x02
        assertEquals("ABCE-02EF", Widescreen.version(rom.inputStream()))
        assertNull(Widescreen.version(rom.copyOf(0x15F).inputStream()))
    }

    @Test fun widescreenIsOffByDefaultAndInOriginal() {
        val patch = WidePatch.parse("02000010:1555>199A/1C72")
        val profile = GameProfile.empty(key)
        assertNull(GraphicsChoice.from(null, true, patch).wideView)
        assertNull(GraphicsChoice.from(profile, true, patch).wideView)
        for (value in 1..2) {
            val wide = GameProfile.decode(profile.copy(overrides = mapOf("widescreen" to value)).encode(), key)
            // The number in memory does not depend on the renderer.
            for (canScale in listOf(true, false)) {
                val choice = GraphicsChoice.from(wide, canScale, patch)
                assertSame(patch[value], choice.wideView)
                assertNull(choice.copy(original = true).wideView)
                assertSame(patch[value], choice.copy(original = true).copy(original = false).wideView)
            }
            assertNull(GraphicsChoice.from(wide, true, null).wideView)
        }
        assertTrue(runCatching { profile.copy(overrides = mapOf("widescreen" to 3)).encode() }.isFailure)
    }

    @Test fun bothShapesKeepTheViewHeightOfTheThor() {
        val upper = Rect(0, 0, 1920, 1080)
        assertEquals(Rect(0, 0, 1920, 1080), ThorPanels.wide(upper, true, false))
        assertEquals(Rect(96, 0, 1728, 1080), ThorPanels.wide(upper, true, false, rows = 10))
        assertEquals(1080, ThorPanels.fit(upper, false).height)
        // Both stay centered on a square lower panel after a swap.
        val lower = Rect(0, 0, 1240, 1080)
        for (rows in listOf(9, 10)) {
            val wide = ThorPanels.wide(lower, false, true, rows = rows)
            assertTrue(lower.contains(wide))
            assertEquals(wide.height * 16, wide.width * rows)
            assertTrue(wide.width > 1200)
        }
    }
}
