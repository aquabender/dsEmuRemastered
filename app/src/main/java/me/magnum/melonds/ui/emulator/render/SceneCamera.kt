package me.magnum.melonds.ui.emulator.render

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Matrix
import android.opengl.GLES30
import me.magnum.melonds.domain.model.Rect
import me.magnum.melonds.domain.model.VideoFiltering
import me.magnum.melonds.domain.model.render.PresentFrameWrapper
import me.magnum.melonds.ui.emulator.DSRenderer
import me.magnum.melonds.ui.emulator.model.RuntimeRendererConfiguration
import java.nio.ByteBuffer

/**
 * Copies what a game shows, as sharp as it was drawn. The game does not notice it, and needs no new frame for it. The
 * panels do not matter either, so there is no menu in the picture. Only the drawing thread may use this.
 */
class SceneCamera(private val context: Context) {
    private var renderer: DSRenderer? = null

    /** The LCD with more to see. What a wide view has beside it is in the picture too. */
    fun take(frame: PresentFrameWrapper): Bitmap {
        val names = IntArray(2)
        GLES30.glGenFramebuffers(1, names, 0)
        GLES30.glGenTextures(1, names, 1)
        try {
            GLES30.glActiveTexture(GLES30.GL_TEXTURE0)
            GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, names[1])
            GLES30.glTexStorage2D(GLES30.GL_TEXTURE_2D, 1, GLES30.GL_RGBA8, WHOLE.width, WHOLE.height)
            GLES30.glBindFramebuffer(GLES30.GL_FRAMEBUFFER, names[0])
            GLES30.glFramebufferTexture2D(GLES30.GL_FRAMEBUFFER, GLES30.GL_COLOR_ATTACHMENT0, GLES30.GL_TEXTURE_2D, names[1], 0)
            check(GLES30.glCheckFramebufferStatus(GLES30.GL_FRAMEBUFFER) == GLES30.GL_FRAMEBUFFER_COMPLETE)
            val touch = variety(read(frame, true, SMALL, SMALL)) > variety(read(frame, false, SMALL, SMALL))
            return turnUpright(read(frame, touch, WHOLE, LCD))
        } finally {
            GLES30.glBindFramebuffer(GLES30.GL_FRAMEBUFFER, 0)
            GLES30.glDeleteFramebuffers(1, names, 0)
            GLES30.glDeleteTextures(1, names, 1)
        }
    }

    /** Draws one LCD in the middle of [whole]. Only the part that the game fills comes back, and it is upside down. */
    private fun read(frame: PresentFrameWrapper, touch: Boolean, whole: Rect, lcd: Rect): Bitmap {
        val renderer = renderer ?: DSRenderer(context).apply {
            updateRendererConfiguration(RuntimeRendererConfiguration(VideoFiltering.SHARP, 1))
            onSurfaceCreated()
            renderer = this
        }
        val tall = Rect(whole.width / 20, 0, whole.width * 9 / 10, whole.height)
        renderer.onSurfaceChanged(whole.width, whole.height)
        renderer.updateScreenAreas(lcd.takeIf { !touch }, lcd.takeIf { touch }, 1f, 1f, false, false, whole, tall)
        renderer.drawFrame(frame)
        val part = when {
            lcd == whole || renderer.sidesVisible || !touch && frame.shape > 1.25f -> whole
            !touch && frame.shape > 1f -> tall
            else -> lcd
        }
        val pixels = ByteBuffer.allocateDirect(part.width * part.height * 4)
        GLES30.glReadPixels(part.x, 0, part.width, part.height, GLES30.GL_RGBA, GLES30.GL_UNSIGNED_BYTE, pixels)
        return Bitmap.createBitmap(part.width, part.height, Bitmap.Config.ARGB_8888).apply {
            setHasAlpha(false)
            copyPixelsFromBuffer(pixels)
        }
    }

    private fun turnUpright(picture: Bitmap) =
        Bitmap.createBitmap(picture, 0, 0, picture.width, picture.height, Matrix().apply { setScale(1f, -1f) }, false)

    companion object {
        private val WHOLE = Rect(0, 0, 1280, 720)
        private val LCD = Rect(160, 0, 960, 720)
        private val SMALL = Rect(0, 0, 256, 192)

        /** How many different colors a [picture] has. A map, a menu or an empty sky has few, and a scene in 3D has many. */
        fun variety(picture: Bitmap): Int {
            val pixels = IntArray(picture.width * picture.height)
            picture.getPixels(pixels, 0, picture.width, 0, 0, picture.width, picture.height)
            return variety(pixels)
        }

        fun variety(pixels: IntArray): Int {
            val seen = java.util.BitSet(4096)
            for (pixel in pixels) seen.set((pixel shr 12 and 0xf00) or (pixel shr 8 and 0xf0) or (pixel shr 4 and 0xf))
            return seen.cardinality()
        }
    }
}
