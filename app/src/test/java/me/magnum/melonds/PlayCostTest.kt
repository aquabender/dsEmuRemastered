package me.magnum.melonds

import me.magnum.melonds.ui.emulator.render.PlayCost
import org.junit.After
import org.junit.Assert.*
import org.junit.Before
import org.junit.Test
import java.util.Locale

class PlayCostTest {
    private val usual = Locale.getDefault()
    @Before fun english() = Locale.setDefault(Locale.ENGLISH)
    @After fun back() = Locale.setDefault(usual)

    /** A device that plays for a while. Each call is one second. */
    private class Device(val cost: PlayCost = PlayCost()) {
        private var cpu = 1000L
        private var frames = 0L
        private var breaks = 0L
        var milliwatts: Int? = 3000
        var celsius: Float? = 31.4f
        var charging = false

        fun second(cpuMs: Long, frames: Long = 60, breaks: Long = 0) = apply {
            cpu += cpuMs
            this.frames += frames
            this.breaks += breaks
            cost.add(PlayCost.Reading(cpu, this.breaks shl 32 or this.frames, milliwatts, celsius, charging))
        }
    }

    @Test fun needsAFewSecondsOfPlay() {
        val device = Device()
        assertNull(device.cost.summary())
        // The first reading is only the start.
        repeat(5) { device.second(600) }
        assertEquals("Processor time and power: play for a few seconds first  ·  battery 31 °C", device.cost.summary())
        device.second(600)
        assertEquals("Last 5 s: 10.0 ms processor time per picture  ·  3.0 W  ·  battery 31 °C", device.cost.summary())
    }

    @Test fun leavesOutPausesAndFastForward() {
        val device = Device()
        repeat(6) { device.second(600) }
        device.second(900, frames = 20, breaks = 1)  // the menu opens
        repeat(5) { device.second(50, frames = 0) }  // it is open
        device.second(900, frames = 30, breaks = 1)  // and closes again
        repeat(3) { device.second(3000, frames = 0, breaks = 400) } // fast forward
        assertEquals("Last 5 s: 10.0 ms processor time per picture  ·  3.0 W  ·  battery 31 °C", device.cost.summary())
        repeat(5) { device.second(1200) }
        assertEquals("Last 10 s: 15.0 ms processor time per picture  ·  3.0 W  ·  battery 31 °C", device.cost.summary())
    }

    @Test fun looksAtTheLastMinute() {
        val device = Device()
        repeat(61) { device.second(6000) }
        assertTrue(device.cost.summary()!!.startsWith("Last 60 s: 100.0 ms"))
        repeat(60) { device.second(300) }
        assertTrue(device.cost.summary()!!.startsWith("Last 60 s: 5.0 ms"))
        device.cost.reset()
        assertNull(device.cost.summary())
    }

    @Test fun aSlowGameCostsMoreForEachPicture() {
        val device = Device()
        repeat(6) { device.second(900, frames = 30) }
        assertTrue(device.cost.summary()!!.startsWith("Last 5 s: 30.0 ms"))
    }

    @Test fun saysWhatTheDeviceSays() {
        val device = Device().apply { milliwatts = null; celsius = null }
        repeat(6) { device.second(600) }
        assertEquals("Last 5 s: 10.0 ms processor time per picture", device.cost.summary())
        device.charging = true
        device.second(600)
        assertEquals("Last 6 s: 10.0 ms processor time per picture  ·  power only without the charger", device.cost.summary())
        // Only the seconds without the charger have a number.
        device.charging = false
        device.milliwatts = 4000
        repeat(3) { device.second(600) }
        assertEquals("Last 9 s: 10.0 ms processor time per picture", device.cost.summary())
        repeat(3) { device.second(600) }
        assertEquals("Last 12 s: 10.0 ms processor time per picture  ·  4.0 W", device.cost.summary())
    }

    @Test fun readsEveryKindOfBattery() {
        assertEquals(3200, PlayCost.milliwatts(-800_000, 4000)) // as Android wants it
        assertEquals(3200, PlayCost.milliwatts(800_000, 4000))  // the other sign
        assertEquals(3200, PlayCost.milliwatts(-800, 4000))     // milliamperes
        assertEquals(6160, PlayCost.milliwatts(-800_000, 7700)) // two cells
        assertNull(PlayCost.milliwatts(0, 4000))
        assertNull(PlayCost.milliwatts(Int.MIN_VALUE, 4000))
        assertNull(PlayCost.milliwatts(-800_000, 0))
        assertNull(PlayCost.milliwatts(Int.MAX_VALUE, 4000))
    }
}
