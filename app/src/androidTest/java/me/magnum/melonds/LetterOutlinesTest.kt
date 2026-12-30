package me.magnum.melonds

import androidx.test.ext.junit.runners.AndroidJUnit4
import me.magnum.melonds.common.LetterOutlines
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import kotlin.concurrent.thread

@RunWith(AndroidJUnit4::class)
class LetterOutlinesTest {
    private class Line(val x: List<Float>, val y: List<Float>)

    private fun linesOf(number: Int): List<Line> {
        val values = LetterOutlines.of(number, UTF_16)!!
        val lines = mutableListOf<Line>()
        var at = 0
        while (at < values.size) {
            val points = values.drop(at + 1).take(values[at].toInt() * 2).chunked(2)
            assertEquals(values[at].toInt(), points.count { it.size == 2 })
            lines += Line(points.map { it[0] }, points.map { it[1] })
            at += 1 + points.size * 2
        }
        return lines
    }

    private fun assertSame(number: Int, encoding: Int, character: Char) =
        assertArrayEquals(LetterOutlines.of(character.code, UTF_16)!!, LetterOutlines.of(number, encoding)!!, 0f)

    @Test fun charactersHaveTheirLinesAndSizes() {
        // An i has a dot and an O has a hole.
        assertTrue("iO".all { linesOf(it.code).size >= 2 })
        for (character in "HpgO8あ漢") assertTrue(linesOf(character.code).all { it.x.size >= 3 })

        // The base line is at 0, and Y goes down.
        val high = linesOf('H'.code)
        assertEquals(0f, high.maxOf { it.y.max() }, 0.01f)
        assertEquals(-0.71f, high.minOf { it.y.min() }, 0.05f)
        assertTrue(linesOf('p'.code).maxOf { it.y.max() } > 0.1f)

        // The strokes are thin.
        val upright = linesOf('l'.code)
        assertTrue(upright.maxOf { it.x.max() } - upright.minOf { it.x.min() } < 0.06f)
    }

    @Test fun numbersMeanWhatTheGameSays() {
        assertSame(0x41, UTF_8, 'A')
        assertSame(0x41, SHIFT_JIS, 'A')
        assertSame(0x82A0, SHIFT_JIS, 'あ')
        assertSame(0x8ABF, SHIFT_JIS, '漢')
        assertSame(0x80, WINDOWS_1252, '€')
        assertSame(0xE9, WINDOWS_1252, 'é')
    }

    @Test fun signsOfAGameAndSpacesAreNoCharacters() {
        for (number in listOf(0, 0x0A, 0x20, 0x3000, 0xD800, 0xE000, 0xF8FF, 0xFFFF)) assertNull(LetterOutlines.of(number, UTF_16))
        for (number in listOf(0x20, 0x8140, 0x82FF)) assertNull(LetterOutlines.of(number, SHIFT_JIS))
        for (number in listOf(0x20, 0x81, 0xA0)) assertNull(LetterOutlines.of(number, WINDOWS_1252))
    }

    @Test fun severalThreadsCanAskAtOnce() {
        val characters = ('!'..'~').toList()
        val alone = characters.map { LetterOutlines.of(it.code, UTF_16) }
        val wrong = java.util.concurrent.atomic.AtomicInteger()
        List(4) {
            thread {
                for ((character, outline) in characters.zip(alone))
                    if (!outline.contentEquals(LetterOutlines.of(character.code, UTF_16))) wrong.incrementAndGet()
            }
        }.forEach { it.join() }
        assertEquals(0, wrong.get())
    }

    private companion object {
        const val UTF_8 = 0
        const val UTF_16 = 1
        const val SHIFT_JIS = 2
        const val WINDOWS_1252 = 3
    }
}
