package me.magnum.melonds

import me.magnum.melonds.domain.model.Rect
import me.magnum.melonds.impl.layout.ThorPanels
import me.magnum.melonds.profiles.GameProfile
import me.magnum.melonds.profiles.GraphicsChoice
import me.magnum.melonds.profiles.HorizonCamera
import org.junit.Assert.*
import org.junit.Test

class HorizonTest {
    private val game = HorizonCamera.game
    private val enabled = GameProfile.empty(game).copy(cameraRule = HorizonCamera.ID)

    @Test fun cameraRequiresAnExplicitRuleAndCompleteBuildIdentity() {
        assertFalse(GraphicsChoice.from(null, true).wide)
        assertFalse(GraphicsChoice.from(GameProfile.empty(game), true).wide)
        assertFalse(GraphicsChoice.from(enabled.copy(cameraRule = "future"), true).wide)
        for (other in listOf(game.copy(code = "TL3E"), game.copy(region = "J"),
            game.copy(revision = 1), game.copy(sha256 = "9".repeat(64)))) {
            val wrong = enabled.copy(game = other)
            assertTrue(runCatching { wrong.validated(other) }.isFailure)
            assertFalse(GraphicsChoice.from(wrong, true).wide)
        }
    }

    @Test fun originalTemporarilyDisablesProjectionEvenOnSoftware() {
        val choice = GraphicsChoice.from(GameProfile.decode(enabled.encode(), game), false)
        assertTrue(choice.wide)
        assertFalse(choice.copy(original = true).wide)
        assertTrue(choice.copy(original = true).copy(original = false).wide)
    }

    @Test fun onlyTheLogicalTopGetsTheWideFrustum() {
        val upper = Rect(0, 0, 1920, 1080)
        val lower = Rect(0, 0, 1080, 1240)
        assertEquals(upper, ThorPanels.horizon(upper, true, false))
        assertEquals(Rect(240, 0, 1440, 1080), ThorPanels.fit(upper, false))
        val swapped = ThorPanels.horizon(lower, false, true)
        assertTrue(lower.contains(swapped))
        assertEquals(swapped.height * 16, swapped.width * 9)
        assertTrue(kotlin.math.abs(lower.height - swapped.y * 2 - swapped.height) <= 1)
        assertEquals(960, ThorPanels.horizon(upper, true, false, 50).width)
    }

    @Test fun stackedAndSwappedRespectInsetsAndTouchBounds() {
        val area = Rect(33, 7, 891, 1531)
        val (a, b) = ThorPanels.viewports(area, null, false)
        for (swap in listOf(false, true)) {
            val wide = ThorPanels.horizon(area, null, swap)
            assertTrue(area.contains(wide))
            assertEquals(wide.height * 16, wide.width * 9)
            if (swap) assertEquals(a!!.bottom, wide.y) else assertEquals(b!!.y, wide.bottom)
        }
    }
}
