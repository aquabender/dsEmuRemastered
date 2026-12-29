package me.magnum.melonds.profiles

import android.app.ActivityManager
import android.content.Context
import me.magnum.melonds.domain.model.RendererConfiguration
import me.magnum.melonds.domain.model.VideoFiltering
import me.magnum.melonds.domain.model.VideoRenderer
import me.magnum.melonds.packs.PackRef

/** The scaled 3D renderer needs GLES 3.1. The final display pass only needs 3.0. */
fun Context.supportsScaled3D(): Boolean =
    (getSystemService(ActivityManager::class.java)?.deviceConfigurationInfo?.reqGlEsVersion ?: 0) >= 0x30001

data class GraphicsChoice(
    val scale: Int = 0,
    val top: Int = 0,
    val touch: Int = 0,
    val original: Boolean = false,
    val horizon: Boolean = false,
    /** The HD pack this game should use. It only counts once it is loaded. */
    val pack: PackRef? = null,
    val packReady: Boolean = false,
    private val view: WideView? = null,
    private val anyGame: Boolean = false,
    private val textureStyle: Int = 0,
    private val softShadows: Int = 0,
    private val rimLight: Int = 0,
    private val sunShadows: Int = 0,
    private val letterStyle: Int = 0,
) {
    val wide get() = horizon && !original
    /** The numbers that a wider view needs in the memory of this game, if any. */
    val wideView get() = view.takeIf { !original }
    /** Whether the emulator should draw more of the 3D world by itself. */
    val wideWorld get() = anyGame && !original
    /** How the emulator should draw textures again, as a value of [Field.textures]. */
    val textures get() = if (original) 0 else textureStyle
    /** How dark the places get where surfaces meet, as a value of [Field.shadows]. */
    val shadows get() = if (original) 0 else softShadows
    /** How bright the edges of things are, as a value of [Field.rim]. */
    val rim get() = if (original) 0 else rimLight
    /** How dark the shadows of the sun are, as a value of [Field.sun]. */
    val sun get() = if (original) 0 else sunShadows
    /** How the emulator should draw the letters of the game, as a value of [Field.letters]. */
    val letters get() = if (original) 0 else letterStyle

    companion object {
        fun from(profile: GameProfile?, canScale: Boolean, widescreen: WidePatch? = null) = if (profile == null) GraphicsChoice() else GraphicsChoice(
            if (canScale) profile[Field.scale3d] else 0, profile[Field.topFilter], profile[Field.touchFilter],
            horizon = HorizonCamera.enabled(profile),
            // Packs draw through the scaled 3D renderer.
            pack = profile.assetPackId?.takeIf { canScale }?.let { PackRef(profile.game, it) },
            view = widescreen?.run { get(Widescreen.effective(profile[Field.widescreen], best, canScale)) },
            anyGame = canScale && profile[Field.widescreen] == Widescreen.ANY_GAME && !HorizonCamera.enabled(profile),
            textureStyle = if (canScale) profile[Field.textures] else 0,
            softShadows = if (canScale) profile[Field.shadows] else 0,
            rimLight = if (canScale) profile[Field.rim] else 0,
            sunShadows = if (canScale) profile[Field.sun] else 0,
            letterStyle = if (canScale) profile[Field.letters] else 0,
        )
    }

    // Never persist the comparison switch. Only explicit profile edits touch disk.
    fun renderer(base: RendererConfiguration): RendererConfiguration = when {
        original -> base.copy(renderer = VideoRenderer.SOFTWARE, internalResolutionScaling = 1)
        scale in 1..8 -> base.copy(renderer = VideoRenderer.OPENGL, internalResolutionScaling = scale)
        // Better textures, letters and light need OpenGL, and more pixels than the DS had to show their detail.
        (packReady || textures > 0 || letters > 0 || shadows > 0 || rim > 0 || sun > 0) && base.renderer != VideoRenderer.OPENGL ->
            base.copy(renderer = VideoRenderer.OPENGL, internalResolutionScaling = 4)
        wideWorld && base.renderer != VideoRenderer.OPENGL ->
            base.copy(renderer = VideoRenderer.OPENGL, internalResolutionScaling = 1)
        else -> base
    }

    fun filter(touchscreen: Boolean, global: VideoFiltering): VideoFiltering {
        if (original) return VideoFiltering.NONE
        return when (if (touchscreen) touch else top) {
            1 -> VideoFiltering.NONE
            2 -> VideoFiltering.LINEAR
            3 -> VideoFiltering.SHARP
            else -> global
        }
    }
}
