package me.magnum.melonds.common

import android.graphics.Paint
import android.graphics.Path
import android.graphics.Typeface
import android.os.Build
import java.nio.charset.Charset
import java.util.Locale

/**
 * The outlines of characters in the typeface of the device. With them the app draws the letters of a game again.
 *
 * The native side calls this, on several threads at once.
 */
object LetterOutlines {
    /** How large the typeface draws the characters. The outlines are for characters of size 1. */
    private const val SIZE = 1000f

    /** How far the lines of an outline can be away from its curves, in the same size. */
    private const val LARGEST_ERROR = 1f

    /** What these numbers mean is in GameFont::Encoding. */
    private const val SHIFT_JIS = 2
    private const val WINDOWS_1252 = 3

    /** Numbers for private use are signs of the game. */
    private val WITHOUT_LETTERS = setOf(
        CharCategory.PRIVATE_USE,
        CharCategory.SURROGATE,
        CharCategory.CONTROL,
        CharCategory.UNASSIGNED,
    )

    /**
     * Returns the closed lines around the ink of a character, one after the other: how many points a line has, then X
     * and Y of each point, with Y going down. Null if the device has no such character.
     */
    @JvmStatic
    fun of(number: Int, encoding: Int): FloatArray? {
        // Older versions of Android cannot say which lines a path has.
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.O) return null

        val character = characterOf(number, encoding) ?: return null
        val paint = Paint().apply {
            // The thinnest one comes closest to lines without a thickness.
            typeface = Typeface.create("sans-serif-thin", Typeface.NORMAL)
            textSize = SIZE
            // Many signs of Japanese look different in Chinese and have the same number.
            textLocale = Locale.JAPAN
        }
        if (!paint.hasGlyph(character)) return null
        val path = Path()
        paint.getTextPath(character, 0, character.length, 0f, 0f, path)
        return if (path.isEmpty) null else linesOf(path.approximate(LARGEST_ERROR))
    }

    private fun characterOf(number: Int, encoding: Int): String? {
        val bytes = if (number < 0x100) byteArrayOf(number.toByte()) else byteArrayOf((number shr 8).toByte(), number.toByte())
        val text = when (encoding) {
            SHIFT_JIS -> String(bytes, Charset.forName("windows-31j"))
            WINDOWS_1252 -> String(bytes, Charset.forName("windows-1252"))
            else -> number.toChar().toString()
        }
        return text.takeIf { it.length == 1 && it[0] != '\uFFFD' && !it[0].isWhitespace() && it[0].category !in WITHOUT_LETTERS }
    }

    /** [points] has the part of the way until there, X and Y for each point. A new line begins where the way does not get longer. */
    private fun linesOf(points: FloatArray): FloatArray {
        val count = points.size / 3
        val starts = (0 until count).filter { it == 0 || points[it * 3] == points[it * 3 - 3] } + count
        val lines = FloatArray(starts.size - 1 + count * 2)
        var at = 0
        for ((start, end) in starts.zipWithNext()) {
            lines[at++] = (end - start).toFloat()
            for (i in start until end) {
                lines[at++] = points[i * 3 + 1] / SIZE
                lines[at++] = points[i * 3 + 2] / SIZE
            }
        }
        return lines
    }
}
