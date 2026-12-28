package me.magnum.melonds

import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import me.magnum.melonds.domain.model.Point
import me.magnum.melonds.profiles.GameKey
import me.magnum.melonds.profiles.GameProfile
import me.magnum.melonds.ui.emulator.input.PenTools
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith

@RunWith(AndroidJUnit4::class)
class PenToolsTest {
    private val key = GameKey("####", "#", 0, "0".repeat(64))
    private val events = mutableListOf<Point?>()
    private val pens = PenTools { events.add(it) }

    private fun motion(type: Int, x: Float, y: Float, use: (MotionEvent) -> Unit) {
        val event = MotionEvent.obtain(0, 0, type, x, y, 0)
        try {
            use(event)
        } finally {
            event.recycle()
        }
    }

    @Test fun padScalesAndLiftsOnlyOnceEvenIfTriggerGoesFirst() {
        val instrumentation = InstrumentationRegistry.getInstrumentation()
        instrumentation.runOnMainSync {
            val map = View(instrumentation.targetContext)
            map.layout(0, 0, 512, 384)
            pens.swapped = true
            pens.profile = GameProfile(2, key, mapOf("layout" to 1, "pad" to 1))
            fun touch(type: Int, x: Float, y: Float) =
                motion(type, x, y) { pens.padTouch(map, it) }
            touch(MotionEvent.ACTION_DOWN, 0f, 0f)
            assertTrue(events.isEmpty())
            pens.key(KeyEvent.KEYCODE_BUTTON_L2, true)
            touch(MotionEvent.ACTION_DOWN, 256f, 192f)
            touch(MotionEvent.ACTION_MOVE, 512f, 384f)
            pens.key(KeyEvent.KEYCODE_BUTTON_L2, false)
            touch(MotionEvent.ACTION_UP, 500f, 380f)
            assertEquals(listOf(Point(128, 96), Point(255, 191), null), events)
            pens.key(KeyEvent.KEYCODE_BUTTON_L2, true)
            touch(MotionEvent.ACTION_DOWN, 0f, 0f)
            touch(MotionEvent.ACTION_CANCEL, 0f, 0f)
            pens.cancel()
            assertEquals(5, events.size)
            assertNull(events.last())
        }
    }

    @Test fun directContactInterruptsSteeringUntilNeutral() {
        pens.profile = GameProfile(2, key, mapOf("steering" to 1))
        fun steer(x: Float) = motion(MotionEvent.ACTION_MOVE, x, 0f, pens::motion)
        steer(-1f)
        pens.direct(true)
        steer(1f)
        pens.direct(false)
        steer(1f)
        assertEquals(listOf(Point(64, 96), null), events)
        steer(0f)
        steer(1f)
        pens.swapped = true
        assertEquals(listOf(Point(64, 96), null, Point(192, 96), null), events)
    }

    @Test fun sticksAndPadTurnWithThePictures() {
        // Like a book: the right side of what the player sees is the lower side of the DS screens.
        pens.quarters = 3
        pens.profile = GameProfile(2, key, mapOf("steering" to 1, "pad" to 1))
        motion(MotionEvent.ACTION_MOVE, 1f, 0f, pens::motion)
        motion(MotionEvent.ACTION_MOVE, 0f, 1f, pens::motion)
        pens.cancel()
        assertEquals(listOf(Point(128, 160), Point(64, 96), null), events)
        events.clear()
        val instrumentation = InstrumentationRegistry.getInstrumentation()
        instrumentation.runOnMainSync {
            val view = View(instrumentation.targetContext)
            view.layout(0, 0, 384, 512)
            pens.swapped = true
            pens.key(KeyEvent.KEYCODE_BUTTON_L2, true)
            motion(MotionEvent.ACTION_DOWN, 100f, 384f) { assertTrue(pens.padTouch(view, it)) }
            // Beyond the edge, the pen stays at it.
            motion(MotionEvent.ACTION_MOVE, 400f, -9f) { assertTrue(pens.padTouch(view, it)) }
            pens.key(KeyEvent.KEYCODE_BUTTON_L2, false)
        }
        assertEquals(listOf(Point(63, 50), Point(255, 191), null), events)
    }

    @Test fun customCursorKeyAndPadNeverShareThePen() {
        pens.profile = GameProfile(2, key, mapOf("cursor" to 1, "press" to 2, "pad" to 2))
        pens.swapped = true
        pens.key(KeyEvent.KEYCODE_BUTTON_R1, true)
        assertEquals(Point(128, 96), pens.pointer)
        pens.key(KeyEvent.KEYCODE_BUTTON_R2, true)
        pens.key(KeyEvent.KEYCODE_BUTTON_R1, false)
        assertTrue(pens.padVisible)
        pens.swapped = false
        assertFalse(pens.padVisible)
        pens.profile = null
        assertNull(pens.pointer)
        assertEquals(listOf(Point(128, 96), null), events)
    }
}
