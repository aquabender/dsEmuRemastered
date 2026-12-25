package me.magnum.melonds.ui.emulator.input

import me.magnum.melonds.domain.model.Point
import me.magnum.melonds.domain.model.Rect

class Stylus(private val release: () -> Unit) {
    private var active = false

    /** A contact has to begin in [start]. Outside the LCD's [rect] it stays at the nearest edge. */
    fun sample(rect: Rect, x: Float, y: Float, down: Boolean, start: Rect = rect): Point? {
        if (down) cancel()
        if (rect.width <= 0 || rect.height <= 0 || !x.isFinite() || !y.isFinite()) {
            cancel()
            return null
        }
        if (down) active = x >= start.x && x < start.right && y >= start.y && y < start.bottom
        if (!active) return null
        return Point(
            ((x - rect.x) * 256 / rect.width).toInt().coerceIn(0, 255),
            ((y - rect.y) * 192 / rect.height).toInt().coerceIn(0, 191),
        )
    }

    fun cancel() {
        if (!active) return
        active = false
        release()
    }
}
