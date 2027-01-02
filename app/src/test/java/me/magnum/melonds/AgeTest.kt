package me.magnum.melonds

import me.magnum.melonds.ui.menu.age
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Test
import java.util.Date

/** What the first page of the menu says about the quick save. */
class AgeTest {
    private val now = Date(1_800_000_000_000)

    private fun minutesAgo(minutes: Long) = age(Date(now.time - minutes * 60_000), now)

    @Test
    fun saysHowLongAgo() {
        assertEquals("Just now", minutesAgo(0))
        assertEquals("1 min ago", minutesAgo(1))
        assertEquals("59 min ago", minutesAgo(59))
        assertEquals("1 h ago", minutesAgo(60))
        assertEquals("23 h ago", minutesAgo(24 * 60 - 1))
    }

    @Test
    fun olderOnesHaveADay() = assertFalse("ago" in minutesAgo(24 * 60))

    /** The clock of the device may have been wrong. */
    @Test
    fun theFutureIsNotNow() {
        assertEquals("Just now", age(Date(now.time + 30_000), now))
        assertFalse("Just now" == minutesAgo(-5) || "ago" in minutesAgo(-5))
    }
}
