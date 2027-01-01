package me.magnum.melonds.ui.menu

import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.view.KeyEvent
import android.view.MotionEvent
import kotlin.math.abs

/**
 * Makes steps out of the cross and the left stick, and repeats them as long as the stick is held. Some pads report their
 * cross twice, as keys and as an axis. That is only one step.
 */
internal class PadSteps(private val step: (code: Int) -> Unit) {
    private val timer = Handler(Looper.getMainLooper())
    private var lastCode = 0
    private var lastTime = 0L
    private var lastStick = false
    private var held = 0
    private val again = object : Runnable {
        override fun run() {
            go(held, true)
            timer.postDelayed(this, 110)
        }
    }

    fun key(code: Int) = go(code, false)

    private fun go(code: Int, stick: Boolean) {
        val now = SystemClock.uptimeMillis()
        val twice = code == lastCode && stick != lastStick && now - lastTime < 60
        if (twice) return
        lastCode = code
        lastTime = now
        lastStick = stick
        step(code)
    }

    /** With [taken], the stick does something else, and only the cross makes steps. */
    fun motion(event: MotionEvent, taken: Boolean = false) {
        fun axis(hat: Int, stick: Int) = event.getAxisValue(hat).let { if (it != 0f || taken) it else event.getAxisValue(stick) }
        val x = axis(MotionEvent.AXIS_HAT_X, MotionEvent.AXIS_X)
        val y = axis(MotionEvent.AXIS_HAT_Y, MotionEvent.AXIS_Y)
        val code = when {
            maxOf(abs(x), abs(y)) < if (held == 0) .6f else .4f -> 0
            abs(y) >= abs(x) -> if (y < 0) KeyEvent.KEYCODE_DPAD_UP else KeyEvent.KEYCODE_DPAD_DOWN
            else -> if (x < 0) KeyEvent.KEYCODE_DPAD_LEFT else KeyEvent.KEYCODE_DPAD_RIGHT
        }
        if (code == held) return
        stop()
        held = code
        if (code == 0) return
        go(code, true)
        timer.postDelayed(again, 350)
    }

    fun stop() {
        held = 0
        timer.removeCallbacks(again)
    }

    companion object {
        fun isStep(code: Int) = code in KeyEvent.KEYCODE_DPAD_UP..KeyEvent.KEYCODE_DPAD_RIGHT
    }
}
