package me.magnum.melonds

import android.opengl.EGL14 as E
import android.opengl.EGLConfig
import android.opengl.EGLExt
import android.opengl.GLES30 as G
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import me.magnum.melonds.domain.model.Rect
import me.magnum.melonds.domain.model.VideoFiltering
import me.magnum.melonds.domain.model.render.PresentFrameWrapper
import me.magnum.melonds.ui.emulator.DSRenderer
import me.magnum.melonds.ui.emulator.model.RuntimeRendererConfiguration
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import java.nio.ByteBuffer

/** Synthetic textures exercise the actual final draw pass, independent of the native 3D backend. */
@RunWith(AndroidJUnit4::class)
class LcdSamplingTest {
    @Test fun separateLcdFiltersAndNoSeamAtNativeScale() = checkTexture(1)
    @Test fun separateLcdFiltersAndNoSeamAtDoubleScale() = checkTexture(2)

    private fun checkTexture(scale: Int) {
        val display = E.eglGetDisplay(E.EGL_DEFAULT_DISPLAY)
        val version = IntArray(2)
        assertTrue(E.eglInitialize(display, version, 0, version, 1))
        val configs = arrayOfNulls<EGLConfig>(1)
        val attributes = intArrayOf(E.EGL_SURFACE_TYPE, E.EGL_PBUFFER_BIT,
            E.EGL_RENDERABLE_TYPE, EGLExt.EGL_OPENGL_ES3_BIT_KHR,
            E.EGL_RED_SIZE, 8, E.EGL_GREEN_SIZE, 8, E.EGL_BLUE_SIZE, 8, E.EGL_NONE)
        assertTrue(E.eglChooseConfig(display, attributes, 0, configs, 0, 1, IntArray(1), 0))
        val config = requireNotNull(configs[0])
        val gl = E.eglCreateContext(display, config, E.EGL_NO_CONTEXT,
            intArrayOf(E.EGL_CONTEXT_CLIENT_VERSION, 3, E.EGL_NONE), 0)
        val w = 256 * scale
        val h = 192 * scale
        val surface = E.eglCreatePbufferSurface(display, config,
            intArrayOf(E.EGL_WIDTH, w * 2, E.EGL_HEIGHT, h * 4, E.EGL_NONE), 0)
        try {
            assertTrue(E.eglMakeCurrent(display, surface, surface, gl))
            val renderer = DSRenderer(InstrumentationRegistry.getInstrumentation().targetContext)
            renderer.onSurfaceCreated()
            renderer.onSurfaceChanged(w * 2, h * 4)
            G.glViewport(0, 0, w * 2, h * 4)
            val id = IntArray(1)
            G.glGenTextures(1, id, 0)
            G.glBindTexture(G.GL_TEXTURE_2D, id[0])
            val rows = h * 2 + scale * 2
            val pixels = ByteBuffer.allocateDirect(w * rows * 4)
            repeat(rows) { y ->
                repeat(w) { x ->
                    // Black/white edge and a saturated green guard band, never visible on either LCD.
                    val guard = y in h until h + 2 * scale
                    val gray = if (x >= w / 2 && !guard) (-1).toByte() else 0.toByte()
                    pixels.put(gray).put(if (guard) (-1).toByte() else gray).put(gray).put((-1).toByte())
                }
            }
            pixels.rewind()
            G.glTexImage2D(G.GL_TEXTURE_2D, 0, G.GL_RGBA, w, rows, 0, G.GL_RGBA, G.GL_UNSIGNED_BYTE, pixels)
            val upper = Rect(0, 0, w * 2, h * 2)
            val lower = Rect(0, h * 2, w * 2, h * 2)
            fun draw(a: Rect, b: Rect, primary: VideoFiltering, secondary: VideoFiltering) {
                renderer.updateScreenAreas(a, b, 1f, 1f, true, false)
                renderer.updateRendererConfiguration(RuntimeRendererConfiguration(primary, scale, secondary))
                renderer.drawFrame(PresentFrameWrapper(true, id[0]))
                assertEquals(G.GL_NO_ERROR, G.glGetError())
            }
            fun green(x: Int, y: Int): Int {
                val pixel = ByteBuffer.allocateDirect(4)
                G.glReadPixels(x, y, 1, 1, G.GL_RGBA, G.GL_UNSIGNED_BYTE, pixel)
                return pixel.get(1).toInt() and 255
            }
            draw(upper, lower, VideoFiltering.LINEAR, VideoFiltering.NONE)
            assertTrue(green(w - 1, h * 3) in 58..70)
            assertEquals(0, green(w - 1, h))
            assertEquals(0, green(w / 2, 2 * h))
            draw(lower, upper, VideoFiltering.LINEAR, VideoFiltering.SHARP)
            assertTrue(green(w - 1, h) in 58..70)
            assertTrue(green(w - 1, h * 3) <= 2)
            assertTrue(green(w, h * 3) >= 253)
            assertEquals(0, green(w / 2, 2 * h - 1))
            assertEquals(0, green(w / 2, 2 * h))

            // A 16:9 top viewport fits inside the same 4:3 slot here. Check its
            // black bar, the live image and the unchanged lower LCD separately.
            fun lamp(x: Int, r: Int, g: Int, b: Int) {
                val pixel = ByteBuffer.allocateDirect(4)
                pixel.put(r.toByte()).put(g.toByte()).put(b.toByte()).put((-1).toByte()).rewind()
                G.glBindTexture(G.GL_TEXTURE_2D, id[0])
                G.glTexSubImage2D(G.GL_TEXTURE_2D, 0, x * scale, 10 * scale, 1, 1,
                    G.GL_RGBA, G.GL_UNSIGNED_BYTE, pixel)
            }
            fun verify(wide: Boolean, swapped: Boolean) {
                renderer.drawFrame(PresentFrameWrapper(true, id[0]))
                assertEquals(G.GL_NO_ERROR, G.glGetError())
                val y = if (swapped) 0 else h * 2
                assertEquals(if (wide) 0 else 255, green(w + 8, y + 4))
                assertEquals(255, green(w + 8, y + h))
                assertEquals(255, green(w + 8, h * 2 - y + 4))
            }
            lamp(10, 255, 0, 255)
            lamp(16, 255, 255, 255)
            for (swap in listOf(false, true)) {
                renderer.updateScreenAreas(if (swap) lower else upper, if (swap) upper else lower,
                    1f, 1f, true, false)
                for (filter in listOf(VideoFiltering.NONE, VideoFiltering.LINEAR, VideoFiltering.SHARP)) {
                    renderer.updateRendererConfiguration(RuntimeRendererConfiguration(filter, scale, horizonWide = true))
                    verify(false, swap)
                    lamp(22, 0, 255, 0)
                    verify(true, swap)
                    lamp(22, 0, 0, 0)
                    verify(false, swap)
                }
            }
        } finally {
            E.eglMakeCurrent(display, E.EGL_NO_SURFACE, E.EGL_NO_SURFACE, E.EGL_NO_CONTEXT)
            E.eglDestroySurface(display, surface)
            E.eglDestroyContext(display, gl)
            E.eglTerminate(display)
        }
    }
}
