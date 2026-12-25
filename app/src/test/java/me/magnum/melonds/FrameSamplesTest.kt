package me.magnum.melonds

import me.magnum.melonds.ui.emulator.render.FrameSamples
import org.junit.Assert.*
import org.junit.Test

class FrameSamplesTest {
    @Test fun reportsOnlyRecentValidSubmissions() {
        val samples = FrameSamples(20)
        assertNull(samples.snapshot())
        samples.add(0L, -1L)
        assertNull(samples.snapshot())
        for (i in 1L..21L) samples.add(i * 10_000_000, (22 - i) * 1_000_000)
        val snapshot = requireNotNull(samples.snapshot())
        assertEquals(20, snapshot.count)
        assertEquals(19.0, snapshot.p95Millis, .0001)
        samples.add(1_000_000_000L, 3_500_000L)
        assertEquals(1, samples.snapshot()!!.count)
        assertEquals(3.5, samples.snapshot()!!.p95Millis, .0001)
        samples.reset()
        assertNull(samples.snapshot())
    }
}
