package me.magnum.melonds.ui.emulator.input

import android.os.SystemClock
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import me.magnum.melonds.domain.model.Point
import me.magnum.melonds.domain.model.Rect
import me.magnum.melonds.impl.layout.Turn
import me.magnum.melonds.profiles.Field
import me.magnum.melonds.profiles.GameProfile
import me.magnum.melonds.profiles.Steering
import kotlin.math.hypot
import kotlin.math.roundToInt

/** Direct finger > held absolute pad > pressed cursor > left stick. */
class PenTools(private val send: (Point?) -> Unit) {
    private val steering = Steering(send)
    var profile: GameProfile?
        get() = steering.profile
        set(value) {
            cancel()
            steering.profile = value
            px = 128f
            py = 96f
            redraw()
        }
    private val buttons = intArrayOf(KeyEvent.KEYCODE_BUTTON_R2, KeyEvent.KEYCODE_BUTTON_L2,
        KeyEvent.KEYCODE_BUTTON_R1, KeyEvent.KEYCODE_BUTTON_L1)
    var redraw: () -> Unit = {}
    var swapped = false
        set(value) {
            if (field != value) cancel()
            field = value
        }
    /** How often the pictures are turned clockwise by a quarter. The sticks point to what the player sees. */
    var quarters = 0
        set(value) {
            if (field != value) cancel()
            field = value
        }
    private var px = 128f
    private var py = 96f
    private var dx = 0f
    private var dy = 0f
    private var lastTick = 0L
    private var pressed = false
    private var finger = false
    private var heldPad = false
    private var padPoint: Point? = null
    private val pad = Stylus {
        padPoint = null
        send(null)
        redraw()
    }
    private val cursorEnabled get() = profile?.get(Field.cursor) == 1
    private val pressKey get() = if (cursorEnabled) buttons[profile!![Field.press]] else -1
    private val padKey get() = if (swapped) when (profile?.get(Field.pad)) {
        1 -> KeyEvent.KEYCODE_BUTTON_L2
        2 -> KeyEvent.KEYCODE_BUTTON_R2
        else -> -1
    } else -1
    val padVisible get() = heldPad && !finger
    val pointer: Point? get() = if (finger) null else padPoint ?: if (cursorEnabled) cursorPoint() else null
    private fun cursorPoint() = Point(px.roundToInt(), py.roundToInt())

    fun cancel() {
        steering.cancel()
        heldPad = false
        pad.cancel()
        if (pressed) send(null)
        pressed = false
        dx = 0f
        dy = 0f
        lastTick = 0
        redraw()
    }

    fun direct(down: Boolean) {
        finger = down
        if (down) cancel()
        steering.finger(down)
        redraw()
    }

    fun captures(axis: Int) = when (axis) {
        MotionEvent.AXIS_X, MotionEvent.AXIS_Y -> steering.enabled
        MotionEvent.AXIS_Z, MotionEvent.AXIS_RZ, MotionEvent.AXIS_RX, MotionEvent.AXIS_RY -> cursorEnabled
        MotionEvent.AXIS_LTRIGGER, MotionEvent.AXIS_BRAKE -> claims(KeyEvent.KEYCODE_BUTTON_L2)
        MotionEvent.AXIS_RTRIGGER, MotionEvent.AXIS_GAS -> claims(KeyEvent.KEYCODE_BUTTON_R2)
        else -> false
    }

    private fun claims(key: Int) = key == pressKey || key == padKey

    fun key(key: Int, down: Boolean): Boolean {
        if (!claims(key)) return false
        if (finger) return true
        if (key == padKey && heldPad != down) {
            if (down) {
                steering.cancel()
                if (pressed) send(null)
                pressed = false
            } else pad.cancel()
            heldPad = down
            redraw()
        } else if (key == pressKey && !heldPad && pressed != down) {
            steering.cancel()
            pressed = down
            send(if (down) cursorPoint() else null)
            redraw()
        }
        return true
    }

    fun motion(event: MotionEvent) {
        if (profile == null) return
        fun trigger(axis: Int, alternate: Int, keyCode: Int) {
            if (!claims(keyCode)) return
            val device = event.device ?: return
            val channel = when {
                device.getMotionRange(axis) != null -> axis
                device.getMotionRange(alternate) != null -> alternate
                else -> return
            }
            key(keyCode, event.getAxisValue(channel) > .5f)
        }
        trigger(MotionEvent.AXIS_LTRIGGER, MotionEvent.AXIS_BRAKE, KeyEvent.KEYCODE_BUTTON_L2)
        trigger(MotionEvent.AXIS_RTRIGGER, MotionEvent.AXIS_GAS, KeyEvent.KEYCODE_BUTTON_R2)
        if (finger || heldPad) return
        val sx = event.getAxisValue(MotionEvent.AXIS_X)
        val sy = event.getAxisValue(MotionEvent.AXIS_Y)
        if (!pressed) steering.move(Turn.uprightX(quarters, sx, sy), Turn.uprightY(quarters, sx, sy))
        if (!cursorEnabled) return
        val standard = event.device?.getMotionRange(MotionEvent.AXIS_Z) != null
        val vx = event.getAxisValue(if (standard) MotionEvent.AXIS_Z else MotionEvent.AXIS_RX)
        val vy = event.getAxisValue(if (standard) MotionEvent.AXIS_RZ else MotionEvent.AXIS_RY)
        val length = hypot(vx, vy)
        val gain = if (length.isFinite() && length > .12f) ((length - .12f) / .88f).coerceAtMost(1f) / length else 0f
        dx = if (gain == 0f) 0f else Turn.uprightX(quarters, vx, vy) * gain
        dy = if (gain == 0f) 0f else Turn.uprightY(quarters, vx, vy) * gain
        if (lastTick == 0L) lastTick = SystemClock.uptimeMillis()
        redraw()
    }

    // Driven only by the view displaying the logical touchscreen, independent of display Hz.
    fun advance(): Boolean {
        if (!cursorEnabled || finger || heldPad || (dx == 0f && dy == 0f)) {
            lastTick = 0
            return false
        }
        val now = SystemClock.uptimeMillis()
        val step = (now - lastTick).coerceIn(0L, 50L) * .2f
        lastTick = now
        px = (px + step * dx).coerceIn(0f, 255f)
        py = (py + step * dy).coerceIn(0f, 191f)
        if (pressed) send(cursorPoint())
        return true
    }

    fun padTouch(view: View, event: MotionEvent): Boolean {
        if (!padVisible) return false
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_MOVE -> {
                val turn = Turn(quarters, view.width, view.height)
                val point = pad.sample(Rect(0, 0, turn.width, turn.height), turn.uprightX(event.x, event.y), turn.uprightY(event.x, event.y),
                    event.actionMasked == MotionEvent.ACTION_DOWN) ?: return false
                padPoint = point
                send(point)
                redraw()
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL, MotionEvent.ACTION_POINTER_UP -> pad.cancel()
        }
        return true
    }
}
