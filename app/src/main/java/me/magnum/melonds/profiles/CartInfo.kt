package me.magnum.melonds.profiles

import java.io.InputStream

/** What the header of a game file says about its cartridge. */
class CartInfo(code: String, maker: String, private val unit: Int, private val capacity: Int, private val revision: Int) {
    // Homemade games often have neither of them.
    val code = code.takeIf { '#' !in it }
    private val maker = maker.takeIf { '#' !in it }

    val region get() = when (code?.last()) {
        'E', 'L' -> "USA"
        'T' -> "USA, Australia"
        'P', 'V', 'W', 'X', 'Y', 'Z' -> "Europe"
        'J' -> "Japan"
        'K' -> "Korea"
        'C' -> "China"
        'D' -> "Germany"
        'F' -> "France"
        'I' -> "Italy"
        'S' -> "Spain"
        'H' -> "Netherlands"
        'M' -> "Sweden"
        'R' -> "Russia"
        'U' -> "Australia"
        'O' -> "World"
        else -> null
    }
    val system get() = when (unit) {
        0 -> "DS"
        2 -> "DS and DSi"
        3 -> "DSi"
        else -> null
    }
    /** The smallest cartridge has 128 KB, and every step up doubles that. */
    val size get() = when (capacity) {
        in 0..2 -> "${128 shl capacity} KB"
        in 3..15 -> "${1 shl (capacity - 3)} MB"
        else -> null
    }
    val badges get() = listOfNotNull(region, system, size, "Rev $revision")
    val id get() = listOfNotNull(code?.let { "Game ID $it" }, maker?.let { "Maker $it" }).joinToString("   ")

    companion object {
        fun read(rom: InputStream): CartInfo? {
            val header = ByteArray(0x20)
            var filled = 0
            while (filled < header.size) {
                val count = rom.read(header, filled, header.size - filled)
                if (count < 0) return null
                filled += count
            }
            fun text(at: Int, count: Int) = (at until at + count).map { header[it].toInt().toChar() }
                .joinToString("") { if (it in 'A'..'Z' || it in '0'..'9') it.toString() else "#" }
            return CartInfo(text(0x0C, 4), text(0x10, 2), header[0x12].toInt(), header[0x14].toInt(), header[0x1E].toInt() and 255)
        }
    }
}
