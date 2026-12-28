package me.magnum.melonds.impl.layout

import me.magnum.melonds.domain.model.Rect
import kotlin.math.nextDown

/**
 * How both LCDs share one panel. The first LCD is the upper, the left or the large one. Which DS screen it shows does
 * not matter here. Everything is upright, and [Turn] brings it onto the panel.
 */
data class OnePanel(
    val kind: Kind = Kind.STACKED,
    /** Between two LCDs of the same size, in DS pixels. */
    val gap: Int = 0,
    /** The small LCD is a quarter, a third or half as wide as the large one. With 0 it is not there. */
    val small: Int = 2,
    /** Where the small LCD is: ↖ ↗ ↙ ↘. In the settings, this is a corner of the panel. */
    val corner: Int = 1,
) {
    enum class Kind { LARGE, STACKED, BESIDE }

    /**
     * The LCDs in [area]. [wide] says that a widescreen view is on. The large LCD stays in the middle then, because its
     * picture grows on both sides. With [sides] the emulator draws more beside any LCD, and keeps room for it.
     */
    fun places(area: Rect, integer: Boolean, wide: Boolean = false, sides: Boolean = false): Pair<Rect, Rect?> {
        // An LCD of 4:3 and a sixth of its width on both sides are 16:9.
        fun largest(width: Int, height: Int) = ThorPanels.fit(Rect(0, 0, if (sides) width * 3 / 4 else width, height), integer)
        return when (kind) {
            Kind.LARGE -> {
                val large = area.middle(largest(area.width, area.height))
                if (small == 0) large to null else {
                    val part = 5 - small
                    val lcd = inCorner(area, ThorPanels.fit(Rect(0, 0, large.width / part, large.height / part), integer))
                    (if (wide || sides) large else aside(area, large, lcd)) to lcd
                }
            }
            Kind.STACKED -> {
                val lcd = largest(area.width, area.height * 192 / (384 + gap))
                val step = lcd.height + lcd.height * gap / 192
                val first = area.middle(lcd.copy(height = lcd.height + step)).copy(height = lcd.height)
                first to first.copy(y = first.y + step)
            }
            Kind.BESIDE -> {
                val lcd = largest(area.width * 1024 / (2048 + gap * if (sides) 3 else 4), area.height)
                val step = lcd.width + lcd.width * gap / 256 + if (sides) lcd.width / 6 * 2 else 0
                val first = area.middle(lcd.copy(width = lcd.width + step)).copy(width = lcd.width)
                first to first.copy(x = first.x + step)
            }
        }
    }

    /** Where a picture of 16 to [rows] goes that takes the place of the [first] or of the second LCD. */
    fun wide(area: Rect, first: Boolean, rows: Int, integer: Boolean = false): Rect? {
        fun largest(width: Int, height: Int): Rect {
            val scale = minOf(width / 16, height / rows).coerceAtLeast(0)
            return area.middle(Rect(0, 0, 16 * scale, rows * scale))
        }
        val (one, two) = places(area, integer)
        return when {
            two == null -> if (first) largest(area.width, area.height) else null
            kind == Kind.LARGE -> if (first) largest(area.width, area.height) else inCorner(area, largest(two.width, area.height))
            kind == Kind.STACKED -> largest(area.width, area.height * 192 / (384 + gap))
                .let { it.copy(y = if (first) one.bottom - it.height else two.y) }
            else -> largest(area.width * 256 / (512 + gap), area.height).let { it.copy(x = if (first) one.right - it.width else two.x) }
        }
    }

    private fun Rect.middle(size: Rect) = size.copy(x = x + (width - size.width) / 2, y = y + (height - size.height) / 2)

    /** With the corner that [Turn] brings to the one from the settings. */
    fun upright(quarters: Int): OnePanel {
        val x = if (right) 1f else -1f
        val y = if (low) 1f else -1f
        return copy(corner = (if (Turn.uprightX(quarters, x, y) > 0) 1 else 0) + if (Turn.uprightY(quarters, x, y) > 0) 2 else 0)
    }

    private val right get() = corner and 1 != 0
    private val low get() = corner and 2 != 0

    private fun inCorner(area: Rect, lcd: Rect) = lcd.copy(
        x = if (right) area.right - lcd.width else area.x,
        y = if (low) area.bottom - lcd.height else area.y,
    )

    /** Moves the large LCD away from the small one, to where the panel has more room. */
    private fun aside(area: Rect, large: Rect, lcd: Rect): Rect {
        val across = area.width - large.width
        val down = area.height - large.height
        return if (across * lcd.height >= down * lcd.width) {
            val rest = maxOf(0, across - lcd.width) / 2
            large.copy(x = if (right) area.x + rest else area.right - large.width - rest)
        } else {
            val rest = maxOf(0, down - lcd.height) / 2
            large.copy(y = if (low) area.y + rest else area.bottom - large.height - rest)
        }
    }
}

/** Brings something upright onto a panel that shows it with [quarters] quarter turns clockwise, and back. */
class Turn(private val quarters: Int, private val panelWidth: Int, private val panelHeight: Int) {
    val odd = quarters and 1 != 0
    /** The size of the panel, seen upright. */
    val width = if (odd) panelHeight else panelWidth
    val height = if (odd) panelWidth else panelHeight

    fun panelX(x: Float, y: Float) = when (quarters) { 1 -> panelWidth - y; 2 -> panelWidth - x; 3 -> y; else -> x }
    fun panelY(x: Float, y: Float) = when (quarters) { 1 -> x; 2 -> panelHeight - y; 3 -> panelHeight - x; else -> y }
    /** Where a finger is, seen upright. */
    fun uprightX(x: Float, y: Float) = when (quarters) { 1 -> y; 2 -> flip(panelWidth, x); 3 -> flip(panelHeight, y); else -> x }
    fun uprightY(x: Float, y: Float) = when (quarters) { 1 -> flip(panelWidth, x); 2 -> flip(panelHeight, y); 3 -> x; else -> y }

    // The first line of pixels is the last one from the other side, and not the one after it.
    private fun flip(size: Int, at: Float) = (size - at).nextDown()

    fun onPanel(rect: Rect) = when (quarters) {
        1 -> Rect(panelWidth - rect.bottom, rect.x, rect.height, rect.width)
        2 -> Rect(panelWidth - rect.right, panelHeight - rect.bottom, rect.width, rect.height)
        3 -> Rect(rect.y, panelHeight - rect.right, rect.height, rect.width)
        else -> rect
    }

    fun upright(rect: Rect) = when (quarters) {
        1 -> Rect(rect.y, panelWidth - rect.right, rect.height, rect.width)
        3 -> Rect(panelHeight - rect.bottom, rect.x, rect.height, rect.width)
        else -> onPanel(rect)
    }

    companion object {
        /** A direction on the panel, seen upright. */
        fun uprightX(quarters: Int, x: Float, y: Float) = when (quarters) { 1 -> y; 2 -> -x; 3 -> -y; else -> x }
        fun uprightY(quarters: Int, x: Float, y: Float) = when (quarters) { 1 -> -x; 2 -> -y; 3 -> x; else -> y }
    }
}
