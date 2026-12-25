package me.magnum.melonds

import me.magnum.melonds.domain.model.RendererConfiguration
import me.magnum.melonds.domain.model.VideoFiltering
import me.magnum.melonds.domain.model.VideoRenderer
import me.magnum.melonds.profiles.GameKey
import me.magnum.melonds.profiles.GameProfile
import me.magnum.melonds.profiles.GraphicsChoice
import org.junit.Assert.*
import org.junit.Test

class GraphicsChoiceTest {
    private val base = RendererConfiguration(VideoRenderer.SOFTWARE, VideoFiltering.LINEAR, true, 1)
    private val key = GameKey("TL3E", "E", 0, "9".repeat(64))
    private val profile = GameProfile(2, key, mapOf("topFilter" to 3, "touchFilter" to 1, "scale3d" to 3))

    @Test fun unsupportedDevicePreservesDataAndUsesSoftware() {
        val choice = GraphicsChoice.from(profile, false)
        assertEquals(base, choice.renderer(base))
        assertEquals(3, GraphicsChoice.from(profile, true).renderer(base).resolutionScaling)
        assertEquals(VideoFiltering.SHARP, choice.filter(false, base.videoFiltering))
        assertEquals(VideoFiltering.NONE, choice.filter(true, base.videoFiltering))
    }

    @Test fun originalIsReversibleAndOverridesGlobalGl() {
        val global = base.copy(renderer = VideoRenderer.OPENGL, internalResolutionScaling = 6)
        val saved = GraphicsChoice.from(profile, true)
        val original = saved.copy(original = true)
        assertEquals(VideoRenderer.SOFTWARE, original.renderer(global).renderer)
        assertEquals(1, original.renderer(global).resolutionScaling)
        for (touch in listOf(true, false)) assertEquals(VideoFiltering.NONE, original.filter(touch, VideoFiltering.LCD))
        assertEquals(3, saved.renderer(global).resolutionScaling)
        assertEquals(global, GraphicsChoice.from(null, true).renderer(global))
    }

    @Test fun allScalesAndOverridesReachTheRenderer() {
        for (scale in 1..8) {
            val draft = profile.copy(overrides = mapOf("scale3d" to scale, "topFilter" to 2))
            val loaded = GameProfile.decode(draft.encode(), key)
            val choice = GraphicsChoice.from(loaded, true)
            assertEquals(VideoRenderer.OPENGL, choice.renderer(base).renderer)
            assertEquals(scale, choice.renderer(base).resolutionScaling)
            assertEquals(VideoFiltering.LINEAR, choice.filter(false, VideoFiltering.NONE))
            assertEquals(VideoFiltering.NONE, choice.filter(true, VideoFiltering.LINEAR))
        }
    }

    @Test fun invalidImportsAreRejectedAndOldProfilesInheritGlobalChoices() {
        for ((name, bad) in listOf("scale3d" to 9, "touchFilter" to -1, "topFilter" to 4)) {
            assertTrue(runCatching { profile.copy(overrides = mapOf(name to bad)).encode() }.isFailure)
        }
        val old = GraphicsChoice.from(GameProfile(2, key, mapOf("steering" to 1)), true)
        assertEquals(VideoFiltering.LCD, old.filter(true, VideoFiltering.LCD))
        assertEquals(base, old.renderer(base))
        assertEquals(1, base.copy(renderer = VideoRenderer.OPENGL, internalResolutionScaling = -4).resolutionScaling)
    }
}
