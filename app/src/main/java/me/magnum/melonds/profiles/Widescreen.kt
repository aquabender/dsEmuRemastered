package me.magnum.melonds.profiles

import android.content.Context
import java.io.InputStream

/**
 * A wider view for one version of a game. [shape] says how much wider than 4:3 it has to be shown.
 * [numbers] are groups for MelonEmulator.setWidescreen. Each is its size, followed by the address,
 * the original and the wide value of every number in it.
 */
class WideView(val shape: Float, val numbers: IntArray)

/**
 * The wider views of one version of a game. Not every game can be shown at 16:9. [world] is for Wide 3D,
 * where the game keeps its shape and only has to send what lies beside the DS picture.
 */
class WidePatch(private val tall: WideView? = null, private val full: WideView? = null, private val world: WideView? = null) {
    /** The highest value of [Field.widescreen] that this game supports with a patch, or 0. */
    val best = if (full != null) 2 else if (tall != null) 1 else 0

    operator fun get(choice: Int): WideView? = when (choice) {
        1 -> tall
        2 -> full ?: tall
        Widescreen.ANY_GAME -> world
        else -> null
    }

    fun with(world: WideView?) = WidePatch(tall, full, world)

    companion object {
        private val number = Regex("(02[0-3][0-9A-F]{4}[02468ACE]):([0-9A-F]{4})>([0-9A-F]{4})(?:/([0-9A-F]{4}))?")

        private class Line(text: String) {
            private val groups = text.trim().split(' ').map { group ->
                group.split(',').map { requireNotNull(number.matchEntire(it)) { "Damaged patch: $it" }.groupValues }
            }
            val hasFull = groups.flatten().map { it[4].isNotEmpty() }.distinct().single()

            fun view(shape: Float, column: Int) = WideView(shape, groups.flatMap { group ->
                listOf(group.size) + group.flatMap { listOf(it[1].toInt(16), it[2].toInt(16), it[column].toInt(16)) }
            }.toIntArray())
        }

        /** Reads the numbers of one line in widescreen.txt. */
        fun parse(text: String) = Line(text).run { WidePatch(view(1.2f, 3), if (hasFull) view(4f / 3, 4) else null) }

        /** Reads the numbers of one line in wide3d.txt. */
        fun parseWorld(text: String) = Line(text).run {
            require(!hasFull) { "Wide 3D has only one shape" }
            view(1f, 3)
        }
    }
}

/** A game file, its [Widescreen.version] and what the app knows about this version. */
class GameIdentity(val key: GameKey, val version: String?, val widescreen: WidePatch?, val cart: CartInfo?)

object Widescreen {
    const val HEADER = 0x160

    /**
     * The value of [Field.widescreen] that works without a patch. The emulator draws the 3D world wider by itself.
     * Some games leave out what lies beside the DS picture. For those that are known, wide3d.txt moves this limit.
     */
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

    /** A damaged line counts as no patch, so the game keeps its own view. */
    private fun <T> find(lines: Sequence<String>, version: String, parse: (String) -> T): T? =
        lines.firstOrNull { it.startsWith("$version ") }?.let { runCatching { parse(it.substringAfter(' ')) }.getOrNull() }

    fun find(lines: Sequence<String>, version: String) = find(lines, version, WidePatch::parse)

    fun findWorld(lines: Sequence<String>, version: String) = find(lines, version, WidePatch::parseWorld)

    fun find(context: Context, version: String): WidePatch? {
        fun <T> read(list: String, find: (Sequence<String>, String) -> T) =
            context.assets.open(list).bufferedReader().useLines { find(it, version) }
        val patch = read("widescreen.txt", ::find)
        val world = read("wide3d.txt", ::findWorld) ?: return patch
        return (patch ?: WidePatch()).with(world)
    }
}
