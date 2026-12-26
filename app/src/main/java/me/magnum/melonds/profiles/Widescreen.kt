package me.magnum.melonds.profiles

import android.content.Context
import java.io.InputStream

/**
 * A wider view for one version of a game. [shape] says how much wider than 4:3 it has to be shown.
 * [numbers] are groups for MelonEmulator.setWidescreen. Each is its size, followed by the address,
 * the original and the wide value of every number in it.
 */
class WideView(val shape: Float, val numbers: IntArray)

/** The wider views of one version of a game. Not every game can be shown at 16:9. */
class WidePatch(private val tall: WideView, private val full: WideView?) {
    /** The highest value of [Field.widescreen] that this game supports. */
    val best = if (full != null) 2 else 1

    operator fun get(choice: Int): WideView? = when (choice) {
        1 -> tall
        2 -> full ?: tall
        else -> null
    }

    companion object {
        private val number = Regex("(02[0-3][0-9A-F]{4}[02468ACE]):([0-9A-F]{4})>([0-9A-F]{4})(?:/([0-9A-F]{4}))?")

        /** Reads the numbers of one line in widescreen.txt. */
        fun parse(text: String): WidePatch {
            val groups = text.trim().split(' ').map { group ->
                group.split(',').map { requireNotNull(number.matchEntire(it)) { "Damaged patch: $it" }.groupValues }
            }
            fun view(shape: Float, column: Int) = WideView(shape, groups.flatMap { group ->
                listOf(group.size) + group.flatMap { listOf(it[1].toInt(16), it[2].toInt(16), it[column].toInt(16)) }
            }.toIntArray())
            val hasFull = groups.flatten().map { it[4].isNotEmpty() }.distinct().single()
            return WidePatch(view(1.2f, 3), if (hasFull) view(4f / 3, 4) else null)
        }
    }
}

/** A game file, its [Widescreen.version] and what the app knows about this version. */
class GameIdentity(val key: GameKey, val version: String?, val widescreen: WidePatch?, val cart: CartInfo?)

object Widescreen {
    const val HEADER = 0x160

    /** The value of [Field.widescreen] that works without a patch. The emulator draws the 3D world wider by itself. */
    const val ANY_GAME = 3

    /** The values that a game can use. [best] is that of its patch, or 0 without one. */
    fun choices(best: Int, canScale: Boolean) = (0..best) + listOfNotNull(ANY_GAME.takeIf { canScale })

    /** What a profile gets. A game without 16:9 uses 16:10 instead. */
    fun effective(value: Int, best: Int, canScale: Boolean) =
        if (value != ANY_GAME) minOf(value, best) else if (canScale) value else 0

    /** Game code and header checksum, which is how the list names a version. */
    fun version(rom: InputStream): String? {
        val header = ByteArray(HEADER)
        var filled = 0
        while (filled < HEADER) {
            val count = rom.read(header, filled, HEADER - filled)
            if (count < 0) return null
            filled += count
        }
        val checksum = (header[0x15F].toInt() and 255 shl 8) or (header[0x15E].toInt() and 255)
        return String(header, 12, 4, Charsets.US_ASCII) + "-%04X".format(checksum)
    }

    /** A damaged line counts as no patch, so the game stays at 4:3. */
    fun find(lines: Sequence<String>, version: String): WidePatch? =
        lines.firstOrNull { it.startsWith("$version ") }
            ?.let { runCatching { WidePatch.parse(it.substringAfter(' ')) }.getOrNull() }

    fun find(context: Context, version: String): WidePatch? =
        context.assets.open("widescreen.txt").bufferedReader().useLines { find(it, version) }
}
