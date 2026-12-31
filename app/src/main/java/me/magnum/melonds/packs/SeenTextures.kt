package me.magnum.melonds.packs

import android.graphics.Bitmap
import androidx.core.graphics.createBitmap

/** The 3D textures that the running game has shown since it was started. renderer/SeenTextures.h collects them. */
internal object SeenTextures {
    /** Those on the screens come first. The list is [full] if there was no room for another one. */
    class All(val textures: List<GameTexture>, val onScreen: Int, val full: Boolean)

    fun all(): All {
        val list = list()
        return All(list.drop(2).map(::GameTexture), list[0], list[1] != 0)
    }

    private external fun list(): IntArray
    external fun name(number: Int): String?
    external fun texels(number: Int): IntArray?
    external fun enlarge(number: Int, style: Int, bitmap: Bitmap): Boolean
}

/** One of them. Its number is never used again, so it is empty after the next game has started. */
internal data class GameTexture(val number: Int) {
    /** What a pack calls it, such as f3-64x32-fcef6b06ba426f84-3fad723e165474db. */
    val id by lazy { SeenTextures.name(number).orEmpty() }
    private val size by lazy { id.split('-').getOrNull(1)?.split('x')?.map(String::toInt) ?: listOf(0, 0) }
    val width get() = size[0]
    val height get() = size[1]

    /** As the DS shows it. An [exact] one keeps the colors of see-through texels for a file, but no screen can show it. */
    fun original(exact: Boolean = false): Bitmap? {
        val texels = SeenTextures.texels(number) ?: return null
        if (texels.size != width * height || texels.isEmpty()) return null
        return createBitmap(width, height).apply {
            isPremultiplied = !exact
            setPixels(texels, 0, width, 0, 0, width, height)
        }
    }

    /** Four times as wide and high, drawn by the filter behind Graphics → Textures. */
    fun large(style: Int): Bitmap? {
        if (width == 0) return null
        val bitmap = createBitmap(width * SCALE, height * SCALE)
        return if (SeenTextures.enlarge(number, style, bitmap)) bitmap else null.also { bitmap.recycle() }
    }

    companion object {
        const val SCALE = 4
        /** The styles of the filter, as Graphics → Textures counts them. */
        const val SMOOTH = 1
        const val SHARP = 2
    }
}
