package me.magnum.melonds

import me.magnum.melonds.domain.model.Point
import me.magnum.melonds.domain.model.Rect
import me.magnum.melonds.impl.layout.Panel
import me.magnum.melonds.impl.layout.PanelPair
import me.magnum.melonds.impl.layout.Routing
import me.magnum.melonds.impl.layout.ThorPanels
import me.magnum.melonds.ui.emulator.input.Stylus
import org.junit.Assert.*
import org.junit.Test

class ThorTest {
    private val top = Panel("wide", "Built-in Screen", 8)
    private val bottom = Panel("compact", "Screen-2", 4)
    private val monitor = Panel("external", "HDMI", 3)
    private val saved = PanelPair(top.key, bottom.key)
    private val area = Rect(0, 0, 1240, 1080)
    private val viewport = ThorPanels.fit(area, false)

    @Test fun fit() {
        assertEquals(Rect(240, 0, 1440, 1080), ThorPanels.fit(Rect(0, 0, 1920, 1080), false))
        assertEquals(Rect(0, 75, 1240, 930), viewport)
        assertEquals(Rect(108, 156, 1024, 768), ThorPanels.fit(area, true))
        assertEquals(Rect(15, 30, 200, 150), ThorPanels.fit(Rect(15, 5, 200, 200), true))
    }

    @Test fun contactBounds() {
        val pen = Stylus {}
        assertEquals(Point(128, 96), pen.sample(viewport, 620f, 540f, true))
        assertEquals(Point(0, 0), pen.sample(viewport, 0f, 75f, true))
        assertEquals(Point(255, 191), pen.sample(viewport, 1239f, 1004f, false))
        assertEquals(Point(255, 0), pen.sample(viewport, 1400f, -100f, false))
        assertNull(pen.sample(viewport, 620f, 74f, true))
        assertNull(pen.sample(viewport, 620f, 1005f, true))
        assertNull(pen.sample(viewport, 1240f, 95f, true))
        assertNull(pen.sample(area.copy(width = 0), 0f, 100f, true))
    }

    @Test fun contactBesideAWideViewActsAtTheEdge() {
        val pen = Stylus {}
        val lcd = Rect(240, 0, 1440, 1080)
        val picture = ThorPanels.beside(lcd, 1920, null)
        assertEquals(Point(0, 96), pen.sample(lcd, 10f, 540f, true, picture))
        // From there on it is an ordinary stroke.
        assertEquals(Point(128, 96), pen.sample(lcd, 960f, 540f, false, picture))
        assertEquals(Point(255, 191), pen.sample(lcd, 1919f, 1079f, true, picture))
        // The LCD itself is as exact as before, and without a wide view nothing beside it counts.
        for (x in 0..255) assertEquals(Point(x, 96), pen.sample(lcd, 240 + (x + .5f) * 5.625f, 540f, true, picture))
        assertNull(pen.sample(lcd, 10f, 540f, true))
        assertNull(pen.sample(lcd, 1700f, 540f, true, lcd))
    }

    @Test fun interruptedDragReleasesExactlyOnce() {
        var releases = 0
        val pen = Stylus { releases++ }
        pen.sample(viewport, 5f, 100f, true)
        pen.sample(viewport, 50f, 125f, false)
        pen.cancel() // swap
        pen.cancel() // late ACTION_CANCEL
        pen.cancel() // reconnect
        assertNull(pen.sample(viewport, 20f, 80f, false))
        assertEquals(1, releases)
    }

    @Test fun hostAndOrderDoNotSetRoles() {
        assertEquals(Routing(bottom, true), ThorPanels.route(top, listOf(monitor, bottom), null, false, true))
        assertEquals(Routing(top, false), ThorPanels.route(bottom, listOf(top, monitor), null, false, true))
        val newId = bottom.copy(id = 15)
        assertEquals(Routing(newId, true), ThorPanels.route(top, listOf(monitor, newId), saved, false, false))
        assertEquals(Routing(top, false), ThorPanels.route(newId, listOf(monitor, top), saved, false, false))
        assertTrue(ThorPanels.route(top, listOf(monitor), null, false, false).identify)
    }

    @Test fun fallback() {
        assertEquals(Routing(), ThorPanels.route(top, listOf(monitor), saved, false, true))
        assertEquals(Routing(), ThorPanels.route(bottom, emptyList(), saved, false, true))
        assertEquals(Routing(), ThorPanels.route(top, listOf(bottom), saved, true, true))
        val (first, second) = ThorPanels.viewports(area, null, false)
        assertEquals(Rect(260, 0, 720, 540), first)
        assertEquals(Rect(260, 540, 720, 540), second)
        assertEquals(viewport to null, ThorPanels.viewports(area, true, false))
        assertEquals(null to viewport, ThorPanels.viewports(area, false, false))
    }
}
