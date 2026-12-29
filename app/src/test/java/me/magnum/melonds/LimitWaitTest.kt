package me.magnum.melonds

import me.magnum.melonds.ui.emulator.render.limitWait
import org.junit.Assert.assertEquals
import org.junit.Test

/** How long the drawing thread waits for the next picture of the game. */
class LimitWaitTest {
    private val now = 5_000_000_000L
    private val frame = 1_000_000_000L / 60

    @Test
    fun `a time that Android names normally stays as it is`() {
        for (deadline in listOf(now - 1, now, now + frame, now + frame * 3 / 2))
            assertEquals(deadline, limitWait(deadline, now))
    }

    @Test
    fun `a time that never comes ends after two pictures`() {
        for (deadline in listOf(Long.MAX_VALUE, now + 5_000_000_000L, now + 3 * frame))
            assertEquals(now + 2_000_000_000L / 60, limitWait(deadline, now))
    }
}
