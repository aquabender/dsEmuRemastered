package me.magnum.melonds

import me.magnum.melonds.common.opengl.VideoFilterShaderProvider
import me.magnum.melonds.domain.model.Rect
import me.magnum.melonds.domain.model.RendererConfiguration
import me.magnum.melonds.domain.model.VideoFiltering
import me.magnum.melonds.domain.model.VideoRenderer
import me.magnum.melonds.impl.layout.ThorPanels
import me.magnum.melonds.profiles.Field
import me.magnum.melonds.profiles.GameKey
import me.magnum.melonds.profiles.GameProfile
import me.magnum.melonds.profiles.GraphicsChoice
import me.magnum.melonds.profiles.HorizonCamera
import me.magnum.melonds.profiles.WidePatch
import me.magnum.melonds.profiles.Widescreen
import org.junit.Assert.*
import org.junit.Test
import java.io.File

class WidescreenTest {
    private val list = File("src/main/assets/widescreen.txt")
    private val worldList = File("src/main/assets/wide3d.txt")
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

    @Test fun aLineForWide3dMovesTheLimitsOfTheGame() {
        val world = WidePatch.parseWorld("02000010:0A01>0EBF,02000012:E3A0>E3A0 02000020:0001>0003")
        assertArrayEquals(intArrayOf(2, 0x02000010, 0x0A01, 0x0EBF, 0x02000012, 0xE3A0, 0xE3A0, 1, 0x02000020, 1, 3), world.numbers)
        // The picture keeps its shape.
        assertEquals(1f, world.shape)
        val good = "ABCE-12EF 02000010:0A01>0EBF"
        assertNotNull(Widescreen.findWorld(sequenceOf("# ABCE-12EF is a comment", "", good), "ABCE-12EF"))
        assertNull(Widescreen.findWorld(sequenceOf(good), "ABCE-12EE"))
        for (numbers in listOf("", "02000010:0A01", "02000010:0A01>0EBF/0EC0", "04000010:0A01>0EBF", "02000010:0A01>0EBF,")) {
            assertNull(numbers, Widescreen.findWorld(sequenceOf("ABCE-12EF $numbers"), "ABCE-12EF"))
        }
        // It neither adds nor hides one of the other two shapes.
        for (patch in listOf(WidePatch(), WidePatch.parse("02000010:1555>199A"), WidePatch.parse("02000010:1555>199A/1C72"))) {
            val both = patch.with(world)
            assertSame(world, both[Widescreen.ANY_GAME])
            assertNull(patch[Widescreen.ANY_GAME])
            assertEquals(patch.best, both.best)
            for (value in 0..2) assertSame(patch[value], both[value])
        }
        assertEquals(0, WidePatch().with(world).best)
    }

    @Test fun everyLineForWide3dIsReadableAndChangesSomething() {
        val lines = worldList.readLines().filter { it.isNotEmpty() && !it.startsWith("#") }
        val versions = lines.map { it.substringBefore(' ') }
        assertEquals(versions, versions.distinct())
        for (line in lines) {
            assertTrue(line, line.matches(Regex("[A-Z0-9]{4}-[0-9A-F]{4} .+")))
            val numbers = WidePatch.parseWorld(line.substringAfter(' ')).numbers
            var at = 0
            val addresses = mutableListOf<Int>()
            while (at < numbers.size) {
                val group = (0 until numbers[at]).map { numbers.copyOfRange(at + 1 + 3 * it, at + 4 + 3 * it) }
                addresses += group.map { it[0] }
                // Something moves, and something else shows that this is the right place.
                assertTrue(line, group.any { it[1] != it[2] })
                assertTrue(line, group.any { it[1] == it[2] })
                at += 1 + 3 * numbers[at]
            }
            assertEquals(line, addresses, addresses.distinct())
        }
        assertTrue(versions.any { it.startsWith("AZEE-") })
        assertEquals(1, versions.count { it.startsWith("TLIE-") })
    }

    @Test fun theLimitsOnlyMoveWithWide3d() {
        val world = WidePatch.parseWorld("02000010:0A01>0EBF")
        val patch = WidePatch.parse("02000010:1555>199A/1C72")
        val profile = GameProfile.empty(key)
        fun choice(value: Int, patch: WidePatch, canScale: Boolean = true) =
            GraphicsChoice.from(profile.copy(overrides = mapOf("widescreen" to value)), canScale, patch)
        for (known in listOf(WidePatch().with(world), patch.with(world))) {
            val wide = choice(Widescreen.ANY_GAME, known)
            assertTrue(wide.wideWorld)
            assertSame(world, wide.wideView)
            assertNull(wide.copy(original = true).wideView)
            // Without OpenGL nothing is drawn beside the LCD, so the game stays as it is.
            assertNull(choice(Widescreen.ANY_GAME, known, false).wideView)
            for (value in 0..2) assertNotSame(world, choice(value, known).wideView)
            assertNull(GraphicsChoice.from(profile, true, known).wideView)
        }
        // A choice that the game does not offer means off, like in the menu.
        for (value in 1..2) assertNull(choice(value, WidePatch().with(world)).wideView)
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
            assertFalse(GraphicsChoice.from(wide, true, patch).wideWorld)
        }
        assertTrue(runCatching { profile.copy(overrides = mapOf("widescreen" to 4)).encode() }.isFailure)
    }

    @Test fun wideWorldNeedsNoPatchButOpenGl() {
        val base = RendererConfiguration(VideoRenderer.SOFTWARE, VideoFiltering.NONE, true, 1)
        val global = base.copy(renderer = VideoRenderer.OPENGL, internalResolutionScaling = 6)
        val wide = GameProfile.empty(key).copy(overrides = mapOf("widescreen" to 3))
        for (patch in listOf(null, WidePatch.parse("02000010:1555>199A/1C72"))) {
            val choice = GraphicsChoice.from(GameProfile.decode(wide.encode(), key), true, patch)
            // The two ways to a wider view never work at the same time.
            assertTrue(choice.wideWorld)
            assertNull(choice.wideView)
            assertEquals(VideoRenderer.OPENGL, choice.renderer(base).renderer)
            assertEquals(1, choice.renderer(base).resolutionScaling)
            assertEquals(global, choice.renderer(global))
            val original = choice.copy(original = true)
            assertFalse(original.wideWorld)
            assertEquals(VideoRenderer.SOFTWARE, original.renderer(base).renderer)
            assertFalse(GraphicsChoice.from(wide, false, patch).wideWorld)
        }
        val sharp = GraphicsChoice.from(wide.copy(overrides = mapOf("widescreen" to 3, "scale3d" to 5)), true)
        assertEquals(5, sharp.renderer(base).resolutionScaling)
        assertFalse(GraphicsChoice.from(null, true).wideWorld)
        assertFalse(GraphicsChoice.from(GameProfile.empty(key), true).wideWorld)
        // Prism Horizon has a wider camera of its own.
        val horizon = GameProfile.empty(HorizonCamera.game).copy(cameraRule = HorizonCamera.ID, overrides = mapOf("widescreen" to 3))
        assertFalse(GraphicsChoice.from(horizon, true).wideWorld)
    }

    @Test fun everyGameOffersOnlyWhatItCanUse() {
        assertEquals(listOf(0, 1, 2, 3), Widescreen.choices(2, true))
        assertEquals(listOf(0, 1, 3), Widescreen.choices(1, true))
        assertEquals(listOf(0, 3), Widescreen.choices(0, true))
        assertEquals(listOf(0, 1), Widescreen.choices(1, false))
        assertEquals(listOf(0), Widescreen.choices(0, false))
        for (best in 0..2) for (canScale in listOf(true, false)) for (value in Field.widescreen.range) {
            val used = Widescreen.effective(value, best, canScale)
            assertTrue(used in Widescreen.choices(best, canScale))
            if (value in Widescreen.choices(best, canScale)) assertEquals(value, used)
        }
        assertEquals("Wide 3D", Field.widescreen.describe(Widescreen.ANY_GAME))
    }

    @Test fun theWideViewGoesOnBesideTheLcd() {
        // The big panel of the Thor has room for nearly all of it.
        val upper = ThorPanels.viewports(Rect(0, 0, 1920, 1080), true, false).first!!
        assertEquals(Rect(240, 0, 1440, 1080), upper)
        assertEquals(Rect(0, 0, 1920, 1080), ThorPanels.beside(upper, 1920, null))
        // The lower one has none.
        val lower = ThorPanels.viewports(Rect(0, 0, 1240, 1080), false, false).second!!
        assertEquals(lower, ThorPanels.beside(lower, 1240, null))
        // A larger panel shows all of it and nothing more.
        assertEquals(Rect(957, 0, 1026, 576), ThorPanels.beside(Rect(1086, 0, 768, 576), 3000, null))
        // Two LCDs above each other do not get in the way. Side by side they do.
        val lcd = Rect(300, 100, 512, 384)
        assertEquals(ThorPanels.beside(lcd, 1200, null), ThorPanels.beside(lcd, 1200, Rect(300, 484, 512, 384)))
        assertEquals(Rect(280, 100, 618, 384), ThorPanels.beside(lcd, 1200, Rect(24, 100, 256, 192)))
        assertEquals(Rect(214, 100, 598, 384), ThorPanels.beside(lcd, 1200, Rect(812, 100, 256, 192)))
        // One on top of the other is the business of the drawing order.
        assertEquals(ThorPanels.beside(lcd, 1200, null), ThorPanels.beside(lcd, 1200, Rect(400, 100, 256, 192)))
    }

    @Test fun filtersKnowTheSizeOfAWideFrame() {
        for (filter in VideoFiltering.entries) {
            val usual = VideoFilterShaderProvider.getShaderSource(filter)
            assertSame(usual.wide, usual.wide)
            assertEquals(usual.textureFiltering, usual.wide.textureFiltering)
            for (code in listOf(usual.wide.vertexShaderSource, usual.wide.fragmentShaderSource)) {
                assertFalse(filter.name, Regex("256").containsMatchIn(code))
            }
            val widened = Regex("342").findAll(usual.wide.vertexShaderSource + usual.wide.fragmentShaderSource).count()
            assertEquals(filter.name, Regex("256").findAll(usual.vertexShaderSource + usual.fragmentShaderSource).count(), widened)
            if (widened == 0) assertSame(usual, usual.wide)
        }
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
