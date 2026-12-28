package me.magnum.melonds

import android.graphics.Color
import android.graphics.PixelFormat
import android.media.ImageReader
import android.opengl.GLES30
import android.os.Parcel
import android.util.Size
import android.view.Surface
import android.view.SurfaceHolder
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import me.magnum.melonds.domain.model.render.PresentFrameWrapper
import me.magnum.melonds.impl.system.CrashReport
import me.magnum.melonds.ui.emulator.EmulatorSurfaceView
import me.magnum.melonds.ui.emulator.model.RuntimeRendererConfiguration
import me.magnum.melonds.ui.emulator.render.EmulatorRenderer
import me.magnum.melonds.ui.emulator.render.GlContext
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File
import java.lang.reflect.Proxy

/** What happens to the picture when Android takes a window away or refuses one. This thread is the drawing thread. */
@RunWith(AndroidJUnit4::class)
class EmulatorSurfaceViewTest {
    private val gl = GlContext()
    private var reader = newReader()
    private val holder = Proxy.newProxyInstance(javaClass.classLoader, arrayOf(SurfaceHolder::class.java)) { _, method, _ ->
        if (method.name == "getSurface") reader.surface else null
    } as SurfaceHolder

    private val renderer = object : EmulatorRenderer {
        var broken = false
        var starts = 0
        var frames = 0
        val sizes = mutableListOf<Size>()

        override fun updateRendererConfiguration(newRendererConfiguration: RuntimeRendererConfiguration?) = Unit
        override fun setLeftRotationEnabled(enabled: Boolean) = Unit
        override fun onSurfaceCreated() { starts++ }
        override fun onSurfaceChanged(width: Int, height: Int) { sizes += Size(width, height) }
        override fun drawFrame(presentFrameWrapper: PresentFrameWrapper) {
            check(!broken) { "broken on purpose" }
            GLES30.glClearColor(0f, 1f, 0f, 1f)
            GLES30.glClear(GLES30.GL_COLOR_BUFFER_BIT)
            frames++
        }
    }

    private lateinit var view: EmulatorSurfaceView
    private val instrumentation = InstrumentationRegistry.getInstrumentation()
    private val reports = CrashReport(instrumentation.targetContext)

    init {
        forgetProblem()
        instrumentation.runOnMainSync { view = EmulatorSurfaceView(instrumentation.targetContext) }
        view.setRenderer(renderer)
        view.onWindowGone = { view.leaveWindow(gl) }
    }

    @After fun end() {
        view.leaveWindow(gl)
        gl.release()
        gl.destroy()
        reader.close()
        forgetProblem()
    }

    private fun forgetProblem() = File(instrumentation.targetContext.filesDir, "last_problem.txt").delete()

    private fun newReader() = ImageReader.newInstance(64, 48, PixelFormat.RGBA_8888, 3)

    private fun open() {
        view.surfaceCreated(holder)
        view.surfaceChanged(holder, PixelFormat.RGBA_8888, 64, 48)
    }

    private fun frame() = view.doFrame(gl, PresentFrameWrapper())

    /** The color of the newest picture on the panel, or null without a new one. */
    private fun shown() = reader.acquireLatestImage()?.use {
        val pixels = it.planes[0].buffer
        Color.rgb(pixels.get(0).toInt() and 255, pixels.get(1).toInt() and 255, pixels.get(2).toInt() and 255)
    }

    @Test fun drawsAsSoonAsTheSizeIsKnown() {
        frame()
        view.surfaceCreated(holder)
        frame()
        assertEquals(0, renderer.starts + renderer.frames)
        view.surfaceChanged(holder, PixelFormat.RGBA_8888, 64, 48)
        frame()
        assertEquals(listOf(Size(64, 48)), renderer.sizes)
        assertEquals(1, renderer.frames)
        assertEquals(Color.GREEN, shown())
    }

    @Test fun letsGoOfAWindowBeforeItGoesAway() {
        open()
        frame()
        assertThrows("only one can draw into a window", IllegalArgumentException::class.java) { reader.surface.lockCanvas(null) }
        view.surfaceDestroyed(holder)
        reader.surface.run { unlockCanvasAndPost(lockCanvas(null)) }
        frame()
        assertEquals(1, renderer.frames)

        reader.close()
        reader = newReader()
        open()
        frame()
        assertEquals("the next window", Color.GREEN, shown())
        assertEquals("the renderer keeps what it has", 1, renderer.starts)
    }

    @Test fun survivesAWindowThatIsGoneAlready() {
        open()
        reader.surface.release()
        frame()
        assertEquals(0, renderer.frames)
        reader.close()
        reader = newReader()
        open()
        frame()
        assertEquals(Color.GREEN, shown())
    }

    @Test fun triesAgainWhenAndroidRefusesTheWindow() {
        val parcel = Parcel.obtain()
        reader.surface.writeToParcel(parcel, 0)
        parcel.setDataPosition(0)
        val other = Surface.CREATOR.createFromParcel(parcel)
        parcel.recycle()
        other.unlockCanvasAndPost(other.lockCanvas(null))
        open()
        frame()
        assertEquals("something else is still in this window", 0, renderer.frames)
        other.release()
        Thread.sleep(150)
        shown()
        frame()
        assertEquals("now it is free", 1, renderer.frames)
        assertEquals(Color.GREEN, shown())
    }

    @Test fun startsAfreshAfterAnError() {
        open()
        renderer.broken = true
        frame()
        val said = reports.lastProblem()?.let(reports::text).orEmpty()
        assertTrue(said, said.contains("failed") && said.contains("broken on purpose"))
        renderer.broken = false
        frame()
        assertEquals("not at once", 0, renderer.frames)
        assertNull(shown())
        Thread.sleep(150)
        frame()
        assertEquals(1, renderer.frames)
        assertEquals("with a new renderer", 2, renderer.starts)
        assertEquals(Color.GREEN, shown())
    }
}
