package me.magnum.melonds.ui.emulator.render

import android.graphics.Bitmap
import android.os.Handler
import android.os.HandlerThread
import android.os.Message
import androidx.core.os.bundleOf
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.withTimeoutOrNull
import me.magnum.melonds.MelonDSAndroidInterface
import me.magnum.melonds.MelonEmulator
import me.magnum.melonds.domain.model.render.PresentFrameWrapper
import me.magnum.melonds.impl.system.CrashReport
import me.magnum.melonds.ui.emulator.EmulatorSurfaceView
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

/** Two pictures of a DS. */
private const val LONGEST_WAIT_NS = 2 * 1_000_000_000L / 60

/**
 * Until when the next picture of the game may take. Android can name a time that never comes, and a paused game has no
 * picture that would end such a wait. A running game has one every 1/60 seconds, so it does not notice the limit.
 */
internal fun limitWait(deadlineNanos: Long, now: Long): Long = minOf(deadlineNanos, now + LONGEST_WAIT_NS)

class FrameRenderCoordinator(private val camera: SceneCamera) {

    internal val frameSamples = FrameSamples()
    private val glContext: GlContext
    private val frameRenderThread = FrameRenderThread()
    private val presentFrameWrapper = PresentFrameWrapper()
    /** In the order in which they are drawn. Every change makes a new list, so neither thread has to wait for the other one. */
    @Volatile private var managedSurfaces = emptyList<EmulatorSurfaceView>()

    init {
        glContext = GlContext(MelonDSAndroidInterface.getEmulatorGlContext())
        frameRenderThread.start()
    }

    /**
     * [last] is for the panel of the activity. Its window is there the whole time, so it is the one that stays current
     * between two frames, whenever the other panel comes or goes.
     */
    fun addSurface(surface: EmulatorSurfaceView, last: Boolean = false) {
        surface.onWindowGone = { frameRenderThread.leaveWindow(surface) }
        managedSurfaces = if (last) managedSurfaces + surface else listOf(surface) + managedSurfaces
    }

    fun removeSurface(surface: EmulatorSurfaceView) {
        managedSurfaces = managedSurfaces - surface
        frameRenderThread.leaveWindow(surface)
    }

    fun renderFrame(frameDeadlineNanos: Long?) {
        frameRenderThread.requestFrameRender(frameDeadlineNanos)
    }

    /** What the game shows now. Null if it has shown nothing yet, or if the drawing thread has no time for it. */
    suspend fun takeScene(): Bitmap? {
        val scene = CompletableDeferred<Bitmap?>()
        return if (frameRenderThread.takeScene(scene)) withTimeoutOrNull(SCENE_TIMEOUT_MS) { scene.await() } else null
    }

    fun stop() {
        frameRenderThread.requestStop()
        frameRenderThread.quitSafely()
        frameRenderThread.join()
    }

    private inner class FrameRenderThread : HandlerThread("FrameRenderThread") {

        @Volatile private var handler: Handler? = null
        @Volatile private var running = true
        private val renderStatistics = RenderStatistics()

        private val frameRenderCallback = object : FrameRenderCallback {
            override fun renderFrame(isValidFrame: Boolean, frameTextureId: Int, shape: Float, sides: Int) {
                val renderStart = System.nanoTime()

                presentFrameWrapper.apply {
                    this.isValidFrame = isValidFrame
                    this.textureId = frameTextureId
                    this.shape = shape
                    this.sides = sides
                }

                managedSurfaces.forEach {
                    it.doFrame(glContext, presentFrameWrapper)
                }

                val renderDuration = System.nanoTime() - renderStart
                renderStatistics.trackRenderEvent(renderDuration)
                if (isValidFrame && managedSurfaces.isNotEmpty()) {
                    frameSamples.add(renderStart, renderDuration)
                }
            }
        }

        override fun onLooperPrepared() {
            handler = object : Handler(looper) {
                override fun handleMessage(msg: Message) {
                    when (msg.what) {
                        MSG_RENDER_FRAME -> renderFrame(msg.data.getLong(MSG_RENDER_FRAME_FRAME_DEADLINE_NS))
                        MSG_STOP -> stopThread()
                    }
                }
            }
        }

        fun requestFrameRender(frameDeadlineNanos: Long?) {
            handler?.removeMessages(MSG_RENDER_FRAME)
            handler?.obtainMessage(MSG_RENDER_FRAME)?.let {
                it.data = bundleOf(MSG_RENDER_FRAME_FRAME_DEADLINE_NS to (frameDeadlineNanos ?: 0L))
                handler?.sendMessage(it)
            }
        }

        /** Returns when this thread has left the window of [surface]. There is a limit, because the UI thread must never hang. */
        fun leaveWindow(surface: EmulatorSurfaceView) {
            if (!running) return
            val left = CountDownLatch(1)
            val waits = handler?.postAtFrontOfQueue {
                surface.leaveWindow(glContext)
                left.countDown()
            }
            if (waits == true && !left.await(LEAVE_WINDOW_TIMEOUT_MS, TimeUnit.MILLISECONDS)) {
                val place = stackTrace
                CrashReport.problem("The drawing thread is still busy with a panel that goes away", IllegalStateException().apply { stackTrace = place })
            }
        }

        fun takeScene(scene: CompletableDeferred<Bitmap?>) = running && handler?.post {
            var picture: Bitmap? = null
            try {
                // Without a panel so far, there is nothing that the context could draw on.
                if (running && glContext.isCurrent) MelonEmulator.presentFrame(0) { isValidFrame, textureId, shape, sides ->
                    if (isValidFrame) picture = camera.take(PresentFrameWrapper(true, textureId, shape, sides))
                }
            } catch (error: Exception) {
                CrashReport.problem("The last scene of the game cannot be copied", error)
            }
            scene.complete(picture)
        } == true

        fun requestStop() {
            running = false
            handler?.sendEmptyMessage(MSG_STOP)
        }

        private fun renderFrame(frameDeadlineNanos: Long) {
            if (!running)
                return

            val deadline = if (frameDeadlineNanos > 0) {
                // Use 2 times the average render duration to be safe. A large margin is required because only the CPU time is being measured and the GPU is performing
                // additional work, which is not being measured. As a future improvement, GPU time can be taken into account as well to obtain a more accurate deadline
                limitWait(frameDeadlineNanos, System.nanoTime()) - (renderStatistics.getMeanRenderDurationNs() * 2f).toLong()
            } else {
                0L
            }
            MelonEmulator.presentFrame(deadline, frameRenderCallback)
        }

        private fun stopThread() {
            managedSurfaces.forEach {
                it.leaveWindow(glContext)
            }
            managedSurfaces = emptyList()

            glContext.release()
            glContext.destroy()
        }
    }

    private class RenderStatistics {
        private var meanRenderDurationNs = 0L
        private var collectedSamples = 0

        fun trackRenderEvent(durationNs: Long) {
            if (collectedSamples < 60) {
                collectedSamples++
            }

            meanRenderDurationNs = (meanRenderDurationNs * (collectedSamples - 1) + durationNs) / collectedSamples
        }

        fun getMeanRenderDurationNs(): Long {
            return meanRenderDurationNs
        }
    }

    private companion object {
        const val MSG_RENDER_FRAME = 1
        const val MSG_STOP = 2

        const val MSG_RENDER_FRAME_FRAME_DEADLINE_NS = "frame-deadline"

        const val LEAVE_WINDOW_TIMEOUT_MS = 1000L
        const val SCENE_TIMEOUT_MS = 800L
    }
}