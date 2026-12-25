package me.magnum.melonds

import me.magnum.melonds.domain.model.Point
import me.magnum.melonds.profiles.Field
import me.magnum.melonds.profiles.GameKey
import me.magnum.melonds.profiles.GameProfile
import me.magnum.melonds.profiles.Steering
import org.junit.Assert.*
import org.junit.Test
import android.view.KeyEvent
import me.magnum.melonds.domain.model.Rect
import me.magnum.melonds.impl.layout.ThorPanels
import me.magnum.melonds.ui.emulator.input.PenTools

class GameProfileTest {
    private val bytes = ByteArray(70000).apply { "ABCE".encodeToByteArray().copyInto(this, 12) }
    private val key = GameKey.read(bytes.inputStream())
    private val profile = GameProfile(2, key, mapOf("steering" to 1, "layout" to 1))

    @Test fun widthCalibrationPreservesPhysicalRoles() {
        val window = Rect(0, 0, 1920, 1080)
        assertEquals(Rect(420, 135, 1080, 810), ThorPanels.viewports(window, true, false, 25).first)
        assertEquals(Rect(240, 0, 1440, 1080), ThorPanels.viewports(window, false, false, 25).second)
        assertEquals(Rect(420, 135, 1080, 810), ThorPanels.viewports(window, false, false, -25).second)
        assertEquals(ThorPanels.viewports(window, null, false), ThorPanels.viewports(window, null, false, 30))
    }

    @Test fun penOwnership() {
        val events = mutableListOf<Point?>()
        val pens = PenTools { events.add(it) }
        pens.profile = profile.copy(overrides = mapOf("cursor" to 1, "pad" to 1))
        assertFalse(pens.key(KeyEvent.KEYCODE_BUTTON_L2, true))
        pens.swapped = true
        assertTrue(pens.key(KeyEvent.KEYCODE_BUTTON_R2, true))
        assertEquals(Point(128, 96), events.last())
        pens.key(KeyEvent.KEYCODE_BUTTON_L2, true)
        assertTrue(pens.padVisible)
        assertNull(events.last())
        pens.direct(true)
        assertFalse(pens.padVisible)
        assertNull(pens.pointer)
        pens.key(KeyEvent.KEYCODE_BUTTON_R2, true)
        pens.direct(false)
        pens.cancel()
        assertEquals(2, events.size)
        assertTrue(runCatching {
            profile.copy(values = mapOf("cursor" to 1, "pad" to 2)).validated(key)
        }.isFailure)
    }

    @Test fun readsFullContent() {
        assertEquals("ABCE", key.code)
        assertEquals("E", key.region)
        bytes[69999] = 1
        val altered = GameKey.read(bytes.inputStream())
        assertNotEquals(key.sha256, altered.sha256)
        for (other in listOf(altered, key.copy(revision = 1), key.copy(region = "P"), key.copy(code = "BIGE"))) {
            assertTrue(runCatching { GameProfile.decode(profile.encode(), other) }.isFailure)
        }
    }

    @Test fun jsonRoundtripAndDefaults() {
        val edit = profile.copy(overrides = mapOf("layout" to 0, "centerY" to 52))
        val restored = GameProfile.decode(edit.encode(), key)
        assertEquals(edit, restored)
        assertEquals(0, restored[Field.layout])
        assertEquals(1, restored.copy(overrides = emptyMap())[Field.layout])
        assertEquals(96, GameProfile.empty(key)[Field.centerY])
        assertEquals(0, GameProfile.empty(key)[Field.steering])
    }

    @Test fun invalidImportsFailClosed() {
        for (text in listOf("{", "{}", profile.encode().replace("steering", "unknown"),
            profile.encode().replace("steering", "curve"), profile.encode().replace("version\":2", "version\":3"),
            profile.encode().replace("layout", "patchAddress"), " ".repeat(16385))) {
            assertTrue(text.take(64), runCatching { GameProfile.decode(text, key) }.isFailure)
        }
    }

    @Test fun migration() {
        val legacy = profile.encode().replace("version\":2", "version\":1").replace("layout", "deadZonePercent")
        val migrated = GameProfile.decode(legacy, key)
        assertEquals(2, migrated.version)
        assertEquals(1, migrated[Field.deadZone])
    }

    @Test fun radialHysteresisAndFingerPriority() {
        val events = mutableListOf<Point?>()
        val pen = Steering { events.add(it) }
        pen.profile = profile
        pen.move(.11f, 0f)
        assertTrue(events.isEmpty())
        pen.move(0f, -1f)
        assertEquals(Point(128, 32), events.last())
        pen.move(.11f, 0f)
        assertEquals(Point(128, 96), events.last())
        pen.move(.08f, 0f)
        assertNull(events.last())
        pen.move(1f, 0f)
        pen.finger(true)
        pen.move(.8f, .4f)
        pen.finger(false)
        pen.move(1f, 0f)
        assertEquals(5, events.size)
        assertNull(events.last())
        pen.move(0f, 0f)
        pen.move(1f, 1f)
        assertEquals(Point(173, 141), events.last())
        pen.profile = null
        assertNull(events.last())
    }
}
