package me.magnum.melonds.packs

import kotlinx.serialization.Serializable
import kotlinx.serialization.json.Json
import me.magnum.melonds.profiles.GameKey

/** The pack.json of an HD pack. docs/packs/README.md describes every field. */
@Serializable
data class PackManifest(
    val format: String,
    val version: Int,
    val id: String,
    val name: String,
    val author: String = "",
    val license: String = "",
    val game: GameKey,
    val textures: List<Texture> = emptyList(),
    val fonts: List<Font> = emptyList(),
) {
    /** The id names the DS texture by its content. The file replaces it. */
    @Serializable
    data class Texture(val id: String, val file: String, val filter: String = "smooth") {
        val smooth get() = filter == "smooth"
    }

    /** A sheet of the game's own glyphs and the same sheet redrawn at a larger scale. */
    @Serializable
    data class Font(val id: String, val source: String, val image: String, val scale: Int, val glyphs: List<Glyph>)

    @Serializable
    data class Glyph(val char: String, val x: Int, val y: Int, val w: Int, val h: Int)

    /** The only files that ever leave the zip. */
    val files get() = (textures.map { it.file } + fonts.flatMap { listOf(it.source, it.image) }).distinct()

    fun validated(expected: GameKey): PackManifest {
        require(format == "twinleaf-pack" && version == 1) { "Unsupported pack version" }
        require(game == expected) { "This pack is for a different game or ROM revision" }
        require(id.matches(ID)) { "Invalid pack id" }
        require(name.isNotBlank() && name.length <= 80 && author.length <= 200 && license.length <= 200) {
            "Invalid pack name, author or license"
        }
        require(textures.isNotEmpty() || fonts.isNotEmpty()) { "This pack is empty" }
        require(textures.size <= MAX_TEXTURES && fonts.size <= MAX_FONTS) { "Too many textures or fonts" }
        for (texture in textures) {
            require(texture.id.matches(TEXTURE)) { "Invalid texture id: ${texture.id.take(80)}" }
            require(texture.filter == "smooth" || texture.filter == "pixel") { "Invalid filter: ${texture.filter.take(20)}" }
        }
        require(textures.distinctBy { it.id }.size == textures.size) { "A texture id appears twice" }
        for (font in fonts) {
            require(font.id.matches(ID)) { "Invalid font id" }
            require(font.scale in 2..16) { "Font scale must be 2 to 16" }
            require(font.glyphs.size in 1..MAX_GLYPHS) { "Too many glyphs" }
            for (glyph in font.glyphs) {
                require(glyph.x in 0..MAX_SIDE && glyph.y in 0..MAX_SIDE && glyph.w in 1..64 && glyph.h in 1..64) {
                    "Invalid glyph cell"
                }
            }
        }
        for (file in files) require(file.length <= 160 && file.matches(FILE)) { "Invalid file name: ${file.take(80)}" }
        return this
    }

    companion object {
        const val MAX_SIDE = 4096
        private const val MAX_TEXTURES = 16384
        private const val MAX_FONTS = 8
        private const val MAX_GLYPHS = 8192
        private val ID = Regex("[A-Za-z0-9_-]{1,64}")

        // Every folder and file starts with a letter or digit, so no path can climb out of the pack.
        private val FILE = Regex("(?:[A-Za-z0-9][A-Za-z0-9 ._-]*/){0,4}[A-Za-z0-9][A-Za-z0-9 ._-]*\\.png")
        private const val SIDE = "(?:8|16|32|64|128|256|512|1024)"
        private val TEXTURE = Regex(
            "(?:f(?:[156]|[234]z?)-${SIDE}x$SIDE-[0-9a-f]{16}-(?:[0-9a-f]{16}|any)|f7-${SIDE}x$SIDE-[0-9a-f]{16}-none)")

        fun decode(text: String, game: GameKey) = Json.decodeFromString(serializer(), text).validated(game)
    }
}
