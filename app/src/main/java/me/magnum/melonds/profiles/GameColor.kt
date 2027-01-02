package me.magnum.melonds.profiles

import kotlin.math.pow
import kotlin.math.roundToInt

/** Finds the color that stands for a game, and makes others of it that texts can lie on. All of them are 0xAARRGGBB. */
internal object GameColor {
    /** For a game whose icon has no color, and for pages that are about no game. */
    const val NONE = 0xff5b8def.toInt()
    const val WHITE = 0xffffffff.toInt()
    const val INK = 0xff14171e.toInt()
    private const val HUES = 24

    /** The color of the hue that most of the colorful [pixels] share, or null if all of them are gray. */
    fun of(pixels: IntArray): Int? {
        // The sums of red, green and blue for each hue, and how much all of its pixels count.
        val sums = Array(HUES) { DoubleArray(4) }
        for (pixel in pixels) {
            if (pixel ushr 24 < 128) continue
            val parts = IntArray(3) { part(pixel, it) }
            val high = parts.max()
            val range = high - parts.min()
            if (range < 24) continue
            val sixth = when (high) {
                parts[0] -> (parts[1] - parts[2]).toDouble() / range + 6
                parts[1] -> (parts[2] - parts[0]).toDouble() / range + 2
                else -> (parts[0] - parts[1]).toDouble() / range + 4
            }
            val sum = sums[(sixth * HUES / 6).toInt() % HUES]
            val weight = range / 255.0
            for (index in 0..2) sum[index] += parts[index] * weight
            sum[3] += weight
        }
        fun near(hue: Int) = listOf(sums[Math.floorMod(hue - 1, HUES)], sums[hue], sums[(hue + 1) % HUES])
        val best = sums.indices.maxBy { hue -> near(hue).let { (before, here, after) -> here[3] + (before[3] + after[3]) / 2 } }
        val weight = near(best).sumOf { it[3] }
        if (weight < pixels.size * .01) return null
        return color { index -> near(best).sumOf { it[index] } / weight }
    }

    /** For the top of a light page. Dark text is easy to read on it. */
    fun tint(color: Int) = lighten(bright(color), .72)

    /** For what is chosen on a dark page. Use [on] for the text on it. */
    fun fill(color: Int): Int {
        val fill = lighten(bright(color), .14)
        return if (luminance(fill) <= .18) fill else lighten(fill, .25)
    }

    /** For text and lines of this color on a dark page. */
    fun glow(color: Int) = lighten(bright(color), .42)

    /** The color of text on [fill]. */
    fun on(fill: Int) = if (luminance(fill) <= .18) WHITE else INK

    /** From 0 for black to 1 for white, as the eye sees it. */
    fun luminance(color: Int) = .2126 * light[part(color, 0)] + .7152 * light[part(color, 1)] + .0722 * light[part(color, 2)]

    private val light = DoubleArray(256) { (it / 255.0).let { part -> if (part <= .04045) part / 12.92 else ((part + .055) / 1.055).pow(2.4) } }

    /** [share] says how much of [other] there is, from 0 to 1. */
    fun mix(color: Int, other: Int, share: Double) = color { part(color, it) * (1 - share) + part(other, it) * share }

    /** The same color with as much light as it can have. */
    private fun bright(color: Int): Int {
        val high = maxOf(1, (0..2).maxOf { part(color, it) })
        return color { part(color, it) * 236.0 / high }
    }

    private fun lighten(color: Int, least: Double): Int {
        for (step in 0..50) mix(color, WHITE, step / 50.0).let { if (luminance(it) >= least) return it }
        return WHITE
    }

    private fun part(color: Int, index: Int) = color shr (16 - 8 * index) and 255

    private fun color(part: (Int) -> Double) =
        (0..2).fold(0xff) { sum, index -> sum shl 8 or part(index).roundToInt().coerceIn(0, 255) }
}
