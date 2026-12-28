package me.magnum.melonds

import me.magnum.melonds.domain.model.Point
import me.magnum.melonds.domain.model.Rect
import me.magnum.melonds.impl.layout.OnePanel
import me.magnum.melonds.impl.layout.OnePanel.Kind
import me.magnum.melonds.impl.layout.ThorPanels
import me.magnum.melonds.impl.layout.Turn
import me.magnum.melonds.profiles.Field
import me.magnum.melonds.profiles.GameKey
import me.magnum.melonds.profiles.GameProfile
import me.magnum.melonds.ui.emulator.input.Stylus
import me.magnum.melonds.ui.menu.Split
import org.junit.Assert.*
import org.junit.Test

class OnePanelTest {
    private val upper = Rect(0, 0, 1920, 1080)
    private val lower = Rect(0, 0, 1240, 1080)
    private val areas = listOf(upper, lower, Rect(0, 0, 1080, 1920), Rect(33, 7, 891, 1531), Rect(80, 0, 2261, 1079), Rect(0, 0, 801, 599))
    private val all = Kind.entries.flatMap { kind ->
        if (kind == Kind.LARGE) (0..3).flatMap { size -> (0..3).map { OnePanel(kind, 0, size, it) } }
        else listOf(0, 8, 90, 96).map { OnePanel(kind, it) }
    }

    @Test fun stackedWithoutAGapIsWhatItAlwaysWas() {
        for (area in areas) for (integer in listOf(false, true)) {
            val half = area.copy(height = area.height / 2)
            val top = ThorPanels.fit(half, integer)
            val center = area.y + half.height
            assertEquals(top.copy(y = center - top.height) to top.copy(y = center), OnePanel().places(area, integer))
            for (rows in listOf(9, 10)) for (first in listOf(true, false)) {
                val scale = minOf(area.width / 16, half.height / rows)
                assertEquals(Rect(area.x + (area.width - 16 * scale) / 2, if (first) center - rows * scale else center, 16 * scale, rows * scale),
                    OnePanel().wide(area, first, rows, integer))
            }
        }
    }

    @Test fun placesOnTheUpperPanelOfAThor() {
        // Both fit side by side with the small one in the corner and nothing covered.
        assertEquals(Rect(0, 0, 1440, 1080) to Rect(1440, 0, 480, 360), OnePanel(Kind.LARGE).places(upper, false))
        assertEquals(Rect(480, 0, 1440, 1080) to Rect(0, 720, 480, 360), OnePanel(Kind.LARGE, corner = 2).places(upper, false))
        assertEquals(Rect(60, 0, 1440, 1080) to Rect(1560, 0, 360, 270), OnePanel(Kind.LARGE, small = 1).places(upper, false))
        assertEquals(Rect(0, 0, 1440, 1080) to Rect(1200, 540, 720, 540), OnePanel(Kind.LARGE, small = 3, corner = 3).places(upper, false))
        assertEquals(Rect(240, 0, 1440, 1080) to null, OnePanel(Kind.LARGE, small = 0).places(upper, false))
        assertEquals(Rect(0, 180, 960, 720) to Rect(960, 180, 960, 720), OnePanel(Kind.BESIDE).places(upper, false))
        assertEquals(Rect(0, 150, 1240, 930) to Rect(828, 0, 412, 309), OnePanel(Kind.LARGE).places(lower, false))
        // 2 times 192 rows and 96 between them
        val (top, bottom) = OnePanel(Kind.STACKED, 96).places(upper, false)
        assertEquals(96f, (bottom!!.y - top.bottom) * 192f / top.height, .5f)
        assertEquals(1080, bottom.bottom - top.y)
        val (left, right) = OnePanel(Kind.BESIDE, 64).places(upper, false)
        assertEquals(64f, (right!!.x - left.right) * 256f / left.width, .5f)
        assertTrue(upper.width - (right.right - left.x) < 8)
    }

    @Test fun screensStayOnThePanelAndKeepTheirShape() {
        for (area in areas) for (one in all) for (integer in listOf(false, true)) for (wide in listOf(false, true)) for (sides in listOf(false, true)) {
            val (first, second) = one.places(area, integer, wide, sides)
            for (lcd in listOfNotNull(first, second)) {
                assertTrue("$one $area $lcd", area.contains(lcd))
                assertEquals(lcd.width * 3, lcd.height * 4)
                if (integer && lcd.width >= 256) assertEquals("$one $area", 0, lcd.width % 256)
            }
            assertEquals(one.kind == Kind.LARGE && one.small == 0, second == null)
            if (one.kind == Kind.STACKED) assertTrue(second!!.y >= first.bottom)
            if (one.kind == Kind.BESIDE) assertTrue(second!!.x >= first.right)
            if (one.kind != Kind.LARGE) assertEquals(first.width, second!!.width)
            if (one.kind == Kind.LARGE && (wide || sides)) assertTrue(kotlin.math.abs(2 * (first.x - area.x) - (area.width - first.width)) <= 1)
            for (rows in listOf(9, 10)) for (isFirst in listOf(true, false)) {
                val view = one.wide(area, isFirst, rows, integer)
                if (view == null) assertTrue(second == null && !isFirst) else {
                    assertTrue("$one $area $view", area.contains(view))
                    assertEquals(view.width * rows, view.height * 16)
                }
            }
        }
    }

    @Test fun theLargeScreenGivesWayToTheSmallOne() {
        for (area in areas) for (size in 1..3) for (corner in 0..3) {
            fun covered(large: Rect, small: Rect) = maxOf(0, minOf(large.right, small.right) - maxOf(large.x, small.x)).toLong() *
                maxOf(0, minOf(large.bottom, small.bottom) - maxOf(large.y, small.y))
            val (large, small) = OnePanel(Kind.LARGE, small = size, corner = corner).places(area, false)
            val middle = ThorPanels.fit(area, false)
            assertEquals(middle.width, large.width)
            assertTrue("$area $size $corner", covered(large, small!!) <= covered(middle, small))
            assertEquals(corner % 2 == 1, small.right == area.right)
            assertEquals(corner >= 2, small.bottom == area.bottom)
        }
    }

    /** 43 columns more on both sides, except for a part of a column at the edge of a panel of 16 to 9. */
    @Test fun wide3dHasRoomInEveryArrangement() {
        for (panel in listOf(upper, lower, Rect(0, 0, 1080, 1920))) for (one in all) {
            val (first, second) = one.places(panel, false, sides = true)
            val views = if (one.kind == Kind.LARGE) listOf(first to null) else listOf(first to second, second!! to first)
            for ((lcd, other) in views) {
                val view = ThorPanels.beside(lcd, panel.width, other)
                val column = lcd.width / 256f
                assertTrue("$one $panel $lcd $view", (lcd.x - view.x) / column > 42.2f && (view.right - lcd.right) / column > 42.2f)
                assertTrue(other == null || view.right <= other.x || other.right <= view.x || one.kind == Kind.STACKED)
            }
        }
        // On both panels of a Thor, stacked screens are as large with it as without it.
        for (panel in listOf(upper, lower)) assertEquals(OnePanel().places(panel, false), OnePanel().places(panel, false, sides = true))
        assertEquals(Rect(240, 0, 1440, 1080), OnePanel(Kind.LARGE).places(upper, false, sides = true).first)
    }

    @Test fun turnsRectanglesAndPointsAlike() {
        for (quarters in 0..3) {
            val turn = Turn(quarters, 1920, 1080)
            assertEquals(if (quarters % 2 == 1) 1080 to 1920 else 1920 to 1080, turn.width to turn.height)
            val rect = Rect(100, 200, 640, 480)
            val panel = turn.onPanel(rect)
            assertTrue(upper.contains(panel))
            assertEquals(rect, turn.upright(panel))
            for ((x, y) in listOf(100f to 200f, 740f to 200f, 100f to 680f, 740f to 680f, 333f to 555f)) {
                val px = turn.panelX(x, y)
                val py = turn.panelY(x, y)
                assertTrue(px >= panel.x && px <= panel.right && py >= panel.y && py <= panel.bottom)
                assertEquals(x, turn.uprightX(px, py), .001f)
                assertEquals(y, turn.uprightY(px, py), .001f)
            }
        }
        // Turned clockwise, the upper left corner of the picture is at the upper right of the panel.
        assertEquals(1920f to 0f, Turn(1, 1920, 1080).run { panelX(0f, 0f) to panelY(0f, 0f) })
        assertEquals(1920f to 1080f, Turn(2, 1920, 1080).run { panelX(0f, 0f) to panelY(0f, 0f) })
        assertEquals(0f to 1080f, Turn(3, 1920, 1080).run { panelX(0f, 0f) to panelY(0f, 0f) })
    }

    @Test fun theSmallScreenIsInTheChosenCornerOfThePanel() {
        for (quarters in 0..3) for (corner in 0..3) {
            val turn = Turn(quarters, upper.width, upper.height)
            val one = OnePanel(Kind.LARGE, corner = corner).upright(quarters)
            val area = turn.upright(upper)
            for (small in listOf(one.places(area, false).second, one.wide(area, false, 9)).map { turn.onPanel(it!!) }) {
                assertEquals("$quarters $corner $small", corner % 2 == 1, small.right == upper.right)
                assertEquals("$quarters $corner $small", corner % 2 == 0, small.x == 0)
                assertEquals("$quarters $corner $small", corner >= 2, small.bottom == upper.bottom)
                assertEquals("$quarters $corner $small", corner < 2, small.y == 0)
            }
        }
    }

    @Test fun directionsTurnWithThePicture() {
        // What the player sees as up, in the picture of the DS
        val up = (0..3).map { Turn.uprightX(it, 0f, -1f) + 0f to Turn.uprightY(it, 0f, -1f) + 0f }
        assertEquals(listOf(0f to -1f, -1f to 0f, 0f to 1f, 1f to 0f), up)
        for (quarters in 0..3) {
            val turn = Turn(quarters, 1000, 1000)
            val x = turn.uprightX(500f + 30, 500f - 70) - turn.uprightX(500f, 500f)
            val y = turn.uprightY(500f + 30, 500f - 70) - turn.uprightY(500f, 500f)
            assertEquals(x, Turn.uprightX(quarters, 30f, -70f), .001f)
            assertEquals(y, Turn.uprightY(quarters, 30f, -70f), .001f)
        }
    }

    @Test fun everyTouchedPixelIsTheOneThatIsSeen() {
        for (quarters in 0..3) for (one in all) {
            val turn = Turn(quarters, upper.width, upper.height)
            val lcd = one.places(turn.upright(upper), false).first
            val view = turn.onPanel(lcd)
            val local = Turn(quarters, view.width, view.height)
            val pen = Stylus {}
            for (point in listOf(Point(0, 0), Point(255, 0), Point(0, 191), Point(255, 191), Point(200, 20))) {
                val x = lcd.x + (point.x + .5f) * lcd.width / 256
                val y = lcd.y + (point.y + .5f) * lcd.height / 192
                val fingerX = turn.panelX(x, y) - view.x
                val fingerY = turn.panelY(x, y) - view.y
                assertEquals("$quarters $one", point, pen.sample(Rect(0, 0, local.width, local.height),
                    local.uprightX(fingerX, fingerY), local.uprightY(fingerX, fingerY), true))
            }
            // The outermost pixels are a part of the picture too.
            for (x in listOf(0f, view.width - 1f)) for (y in listOf(0f, view.height - 1f)) {
                val point = pen.sample(Rect(0, 0, local.width, local.height), local.uprightX(x, y), local.uprightY(x, y), true)
                assertTrue("$quarters $one $x $y $point", point != null && point.x in listOf(0, 255) && point.y in listOf(0, 191))
            }
        }
    }

    @Test fun theMenuAndTheGameShareAPanel() {
        val dp = 1.625f
        val split = Split.of(1920, 1080, dp)!!
        assertEquals(Rect(0, 0, 960, 1080), split.menu)
        assertEquals(split.picture.width / 1920f, split.picture.height / 1080f, .002f)
        assertTrue(split.picture.width > 900)
        for ((width, height, density) in listOf(Triple(1920, 1080, 1.625f), Triple(1920, 1080, 2f), Triple(1240, 1080, 2f),
            Triple(2340, 1080, 2.75f), Triple(1080, 2340, 2.75f), Triple(1080, 1920, 1.625f), Triple(2560, 1600, 2f))) {
            val panel = Rect(0, 0, width, height)
            val (menu, picture, caption) = Split.of(width, height, density)!!
            for (part in listOf(menu, picture, caption)) assertTrue("$panel $part", panel.contains(part))
            for ((a, b) in listOf(menu to picture, menu to caption, picture to caption)) {
                assertTrue("$panel $a $b", a.right <= b.x || b.right <= a.x || a.bottom <= b.y || b.bottom <= a.y)
            }
            assertEquals(width.toFloat() / height, picture.width.toFloat() / picture.height, .02f)
            assertTrue(if (width >= height) menu.width >= 400 * density else menu.height >= 360 * density)
        }
        assertNull("a small phone", Split.of(1180, 720, 2f))
        assertNull(Split.of(0, 0, 2f))
    }

    @Test fun profilesKeepTheChoicesForOnePanel() {
        val key = GameKey("ABCE", "E", 0, "9".repeat(64))
        val profile = GameProfile.empty(key).with(Field.turn, 3).with(Field.large, 1)
        val restored = GameProfile.decode(profile.encode(), key)
        assertEquals(3, restored[Field.turn])
        assertEquals(1, restored[Field.large])
        assertEquals("the choice for two panels is another one", 0, restored[Field.layout])
        for (wrong in listOf(Field.turn to 4, Field.turn to -1, Field.large to 2)) {
            assertTrue(runCatching { GameProfile.empty(key).with(wrong.first, wrong.second).encode() }.isFailure)
        }
    }
}
