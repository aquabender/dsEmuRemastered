package me.magnum.melonds.ui.emulator.input

import android.annotation.SuppressLint
import android.view.MotionEvent
import android.view.View
import me.magnum.melonds.MelonEmulator
import me.magnum.melonds.domain.model.Input
import me.magnum.melonds.domain.model.Rect
import me.magnum.melonds.impl.layout.Turn

class TouchscreenInputHandler(
    listener: IInputListener,
    private val average: Boolean,
    /** How often the picture is turned clockwise by a quarter. */
    private val quarters: Int = 0,
) : BaseInputHandler(listener) {
    private val stylus = Stylus {
        inputListener.onKeyReleased(Input.TOUCHSCREEN)
        MelonEmulator.onScreenRelease()
    }

    fun cancel() = stylus.cancel()

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouch(v: View, event: MotionEvent) = touch(v, event, Rect(0, 0, v.width, v.height))

    /** A contact may begin anywhere in [start], which is in the local coordinates of the LCD view like [event]. */
    fun touch(v: View, event: MotionEvent, start: Rect): Boolean {
        val action = event.actionMasked
        when (action) {
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                cancel()
                return true
            }
            MotionEvent.ACTION_MOVE, MotionEvent.ACTION_DOWN,
            MotionEvent.ACTION_POINTER_DOWN, MotionEvent.ACTION_POINTER_UP -> Unit
            else -> return false
        }
        val down = action == MotionEvent.ACTION_DOWN
        val skip = if (action == MotionEvent.ACTION_POINTER_UP) event.actionIndex else -1
        val turn = Turn(quarters, v.width, v.height)
        val viewport = Rect(0, 0, turn.width, turn.height)
        val picture = turn.upright(start)
        // Android already transforms events to this LCD view's local coordinates.
        for (history in 0..event.historySize) {
            var x = 0f
            var y = 0f
            var count = 0
            for (i in 0 until event.pointerCount) {
                if (i == skip) continue
                x += if (history == event.historySize) event.getX(i) else event.getHistoricalX(i, history)
                y += if (history == event.historySize) event.getY(i) else event.getHistoricalY(i, history)
                count++
                if (!average) break
            }
            x /= count
            y /= count
            val point = stylus.sample(viewport, turn.uprightX(x, y), turn.uprightY(x, y), down && history == 0, picture) ?: return false
            if (down && history == 0) inputListener.onKeyPress(Input.TOUCHSCREEN)
            inputListener.onTouch(point)
        }
        return true
    }
}
