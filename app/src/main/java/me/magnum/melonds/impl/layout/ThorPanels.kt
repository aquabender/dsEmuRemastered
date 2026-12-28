package me.magnum.melonds.impl.layout

import me.magnum.melonds.domain.model.Rect

// Keys describe the panel across reconnects. Android display IDs only locate live windows.
data class Panel(val key: String, val name: String, val id: Int)
data class PanelPair(val upper: String, val lower: String)
data class Routing(val peer: Panel? = null, val hostUpper: Boolean = true, val identify: Boolean = false)

object ThorPanels {
    /** DS pixels on each side of an LCD in a frame with a wide view. The native side has the same number. */
    const val SIDE = 43

    fun route(host: Panel, candidates: List<Panel>, saved: PanelPair?, single: Boolean, thor: Boolean): Routing {
        if (single) return Routing()
        val peers = candidates.filter { it.id != host.id }
        if (peers.isEmpty()) return Routing()
        if (saved != null) {
            val upper = host.key == saved.upper
            if (!upper && host.key != saved.lower) return Routing()
            val key = if (upper) saved.lower else saved.upper
            val match = peers.filter { it.key == key }
            return when (match.size) {
                0 -> Routing()
                1 -> Routing(match.single(), upper)
                else -> Routing(identify = true)
            }
        }
        if (thor) {
            val other = when (host.name) {
                "Built-in Screen" -> "Screen-2"
                "Screen-2" -> "Built-in Screen"
                else -> null
            }
            peers.singleOrNull { it.name == other }?.let {
                return Routing(it, host.name == "Built-in Screen")
            }
            // Never silently send the second LCD to a newly attached monitor.
        }
        return Routing(identify = true)
    }

    fun fit(area: Rect, integer: Boolean): Rect {
        val units = minOf(area.width / 4, area.height / 3).coerceAtLeast(0)
        val scale = if (integer && units >= 64) units / 64 * 64 else units
        val w = 4 * scale
        val h = 3 * scale
        return Rect(area.x + (area.width - w) / 2, area.y + (area.height - h) / 2, w, h)
    }

    // Only the 3D LCD has an alternate frame. Preserve the touch viewport and
    // its inverse mapping even if the physical panels are reversed or stacked.
    fun wide(area: Rect, upper: Boolean?, swapped: Boolean, trim: Int = 0, rows: Int = 9): Rect {
        if (upper == null) return requireNotNull(OnePanel().wide(area, !swapped, rows))
        val reduction = (if (upper) trim else -trim).coerceIn(0, 60)
        val units = minOf(area.width / 16, area.height / rows).coerceAtLeast(0)
        val scale = units * (100 - reduction) / 100
        val w = 16 * scale
        val h = rows * scale
        return Rect(area.x + (area.width - w) / 2, area.y + (area.height - h) / 2, w, h)
    }

    /** An LCD together with the space beside it that a wide view can use. The LCD itself stays where it is. */
    fun beside(lcd: Rect, panelWidth: Int, other: Rect?): Rect {
        var left = lcd.x - lcd.width * SIDE / 256
        var right = lcd.right + lcd.width * SIDE / 256
        if (other != null && other.y < lcd.bottom && lcd.y < other.bottom) {
            if (other.right <= lcd.x) left = maxOf(left, other.right)
            if (other.x >= lcd.right) right = minOf(right, other.x)
        }
        left = maxOf(left, 0).coerceAtMost(lcd.x)
        right = minOf(right, panelWidth).coerceAtLeast(lcd.right)
        return lcd.copy(x = left, width = right - left)
    }

    fun viewports(area: Rect, upper: Boolean?, integer: Boolean, trim: Int = 0): Pair<Rect?, Rect?> {
        if (upper == null) return OnePanel().places(area, integer)
        val capped = fit(area, integer)
        val reduction = (if (upper) trim else -trim).coerceIn(0, 60)
        val width = capped.width * (100 - reduction) / 100
        val full = if (reduction == 0) capped else fit(
            area.copy(x = area.x + (area.width - width) / 2, width = width), false,
        )
        return if (upper) full to null else null to full
    }
}
