package me.magnum.melonds.ui.emulator

import android.content.Context
import android.opengl.EGLSurface
import android.opengl.GLES30
import android.os.SystemClock
import android.util.AttributeSet
import android.util.Size
import android.view.Surface
import android.view.SurfaceHolder
import android.view.SurfaceView
import me.magnum.melonds.domain.model.render.PresentFrameWrapper
import me.magnum.melonds.impl.system.CrashReport
import me.magnum.melonds.ui.emulator.model.RuntimeRendererConfiguration
import me.magnum.melonds.ui.emulator.render.EmulatorRenderer
import me.magnum.melonds.ui.emulator.render.GlContext

/**
 * The picture of the game on a panel. The UI thread only says which window there is, and the drawing thread does the rest.
 * Android takes a window away as soon as [surfaceDestroyed] returns, so the drawing thread has to be out of it by then.
 */
class EmulatorSurfaceView(context: Context, attrs: AttributeSet? = null) : SurfaceView(context, attrs), SurfaceHolder.Callback {

    /** Android uses the same [Surface] for one window after the other. This is a new object for each of them. */
    private class Window(val surface: Surface) {
        /** Null until Android says how large the window is. There is nothing to draw before that. */
        @Volatile var size: Size? = null
    }

    @Volatile private var window: Window? = null
    private var renderer: EmulatorRenderer? = null

    /** Makes the drawing thread leave the window, and returns when it is out. */
    var onWindowGone: (() -> Unit)? = null

    init {
        holder.addCallback(this)
    }

    fun setRenderer(emulatorRenderer: EmulatorRenderer) {
        renderer = emulatorRenderer
    }

    fun updateRendererConfiguration(newRendererConfiguration: RuntimeRendererConfiguration?) {
        renderer?.updateRendererConfiguration(newRendererConfiguration)
    }

    override fun surfaceCreated(holder: SurfaceHolder) {
        window = Window(holder.surface)
    }

    override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) {
        window?.size = if (width > 0 && height > 0) Size(width, height) else null
    }

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        window = null
        onWindowGone?.invoke()
    }

    // The rest belongs to the drawing thread.

    private var drawnWindow: Window? = null
    private var drawnSize: Size? = null
    private var windowSurface: EGLSurface? = null
    private var isRendererReady = false
    private var failures = 0
    private var nextTry = 0L

    fun doFrame(glContext: GlContext, presentFrameWrapper: PresentFrameWrapper) {
        val window = window
        if (window !== drawnWindow) {
            leaveWindow(glContext)
            drawnWindow = window
            failures = 0
            nextTry = 0L
        }
        val size = window?.size ?: return
        val renderer = renderer ?: return
        if (SystemClock.uptimeMillis() < nextTry) return

        try {
            val target = windowSurface ?: glContext.createWindowSurface(window.surface).also { windowSurface = it }
            glContext.use(target)
            GLES30.glViewport(0, 0, size.width, size.height)
            if (!isRendererReady) {
                renderer.onSurfaceCreated()
                isRendererReady = true
                drawnSize = null
            }
            if (size != drawnSize) {
                renderer.onSurfaceChanged(size.width, size.height)
                drawnSize = size
            }
            renderer.drawFrame(presentFrameWrapper)
            glContext.swapBuffers(target)
            failures = 0
        } catch (error: Exception) {
            // A panel that cannot be drawn on must not end the game. It gets a fresh start in a moment, and longer breaks each time.
            if (failures++ == 0) CrashReport.problem("Drawing on panel ${display?.displayId} failed", error)
            leaveWindow(glContext)
            if (error !is GlContext.GlContextException) isRendererReady = false
            nextTry = SystemClock.uptimeMillis() + minOf(100L * failures, 2000L)
        }
    }

    /** Lets go of the window. Later frames start again with the window that is there then. */
    fun leaveWindow(glContext: GlContext) {
        windowSurface?.let(glContext::destroyWindowSurface)
        windowSurface = null
    }
}
