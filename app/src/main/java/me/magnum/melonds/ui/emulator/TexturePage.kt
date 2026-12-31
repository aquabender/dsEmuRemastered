package me.magnum.melonds.ui.emulator

import android.graphics.Bitmap
import android.graphics.Color
import android.graphics.drawable.GradientDrawable
import android.util.LruCache
import android.view.Gravity
import android.view.View
import android.widget.ImageView
import android.widget.LinearLayout
import androidx.core.graphics.scale
import androidx.core.view.doOnAttach
import androidx.core.view.doOnDetach
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import me.magnum.melonds.packs.GameTexture
import me.magnum.melonds.packs.PackExport
import me.magnum.melonds.packs.SeenTextures
import me.magnum.melonds.ui.menu.PageBuilder
import me.magnum.melonds.ui.menu.Press
import kotlin.math.roundToInt

/** The Textures tab: everything that the 3D scene has shown, and a button that [save]s it as a pack. */
internal class TexturePage(private val scope: CoroutineScope, private val refresh: () -> Unit, private val save: () -> Unit) {
    /** The first texture on the open page of the list. */
    private var first = 0
    private var chosen: GameTexture? = null

    private data class Picture(val texture: GameTexture, val style: Int, val size: Int)

    private val pictures = object : LruCache<Picture, Bitmap>(24 shl 20) {
        override fun sizeOf(key: Picture, value: Bitmap) = value.byteCount
    }

    /** [style] is that of the enlarged images. A [note] says why there may be fewer textures than somebody expects. */
    fun show(page: PageBuilder, style: Int, note: String?) = with(page) {
        val all = SeenTextures.all()
        val textures = all.textures
        if (note != null) text(note)
        if (textures.isEmpty()) return text("Nothing yet. A texture is here as soon as the 3D scene of the game has shown it.")

        val export = PackExport.state.value
        val words = action("Save as an HD pack", describe(export) ?: "All of them as a zip, four times as large, with the originals beside them",
            if (export.running) Press("Cancel") { PackExport.cancel() } else Press("Save file", primary = true, action = save))
        val progress = scope.launch {
            PackExport.state.collect { now ->
                if (now.running != export.running || now.news != export.news) refresh()
                else if (now.running) words.write(describe(now).orEmpty())
            }
        }
        words.view.doOnAttach { view -> view.doOnDetach { progress.cancel() } }

        // Beside the list, or above it, there is one of them in large.
        val beside = if (width >= 420) minOf(300, width * 2 / 5) else 0
        val room = width - beside - 62
        val columns = maxOf(3, room / 92)
        val tile = minOf(100, room / columns - 8)
        val size = columns * ROWS
        first = if (first < 0) (textures.size - 1) / size * size else if (first >= textures.size) 0 else first / size * size
        val last = minOf(first + size, textures.size)
        val range = if (textures.size > size) "${first + 1} to $last of ${PackExport.count(textures.size)}" else PackExport.count(textures.size)
        val about = "${all.onScreen} on screen now, and they come first" + if (all.full) ". The list has no room for more" else ""
        // Both buttons are always there, so that none is suddenly under the finger. They go around at the ends.
        if (textures.size > size) action(range, about, Press("Previous") { turn(first - size) }, Press("Next") { turn(first + size) })
        else info(range, about)

        val shown = chosen?.takeIf { it in textures } ?: textures.first()
        side = details(shown, style, if (beside > 0) (beside - 36) / 2 else 110)
        for (group in textures.subList(first, last).chunked(columns)) {
            val line = ui.row().apply { gravity = Gravity.CENTER_HORIZONTAL }
            val tiles = group.map { texture ->
                picture(texture, 0, tile, texture == shown).apply {
                    foreground = ui.ring(8)
                    setOnClickListener {
                        chosen = texture
                        refresh()
                    }
                }
            }
            for (view in tiles) line.addView(view, LinearLayout.LayoutParams(ui.dp(tile), ui.dp(tile)).apply { setMargins(ui.dp(4), 0, ui.dp(4), 0) })
            // The last row starts where the others do.
            repeat(columns - group.size) { line.addView(View(ui.context), LinearLayout.LayoutParams(ui.dp(tile) + 2 * ui.dp(4), 1)) }
            add(line, tiles.map(::stop))
        }
    }

    private fun turn(to: Int) {
        first = to
        refresh()
    }

    private fun describe(export: PackExport.State) = if (export.running) "Writing ${export.done} of ${PackExport.count(export.all)}…" else export.news

    /** One texture as the game has it, and beside it as the pack will show it. */
    private fun PageBuilder.details(texture: GameTexture, style: Int, size: Int): View = ui.column(6).apply {
        addView(ui.row().apply {
            gravity = Gravity.CENTER_HORIZONTAL
            for ((name, look) in listOf("Original" to 0, "4×" to style)) addView(ui.column().apply {
                addView(picture(texture, look, size), LinearLayout.LayoutParams(ui.dp(size), ui.dp(size)))
                addView(ui.label(name, 13, ui.soft).apply { gravity = Gravity.CENTER })
            }, LinearLayout.LayoutParams(-2, -2).apply { setMargins(ui.dp(4), 0, ui.dp(4), 0) })
        })
        addView(ui.label("${texture.width} × ${texture.height}  ·  ${colors(texture)}", 15, ui.ink, true))
        addView(ui.label(texture.id, 12, ui.soft))
    }

    private fun colors(texture: GameTexture) = when (texture.id.getOrNull(1)) {
        '1' -> "32 colors, see-through"
        '2' -> "4 colors"
        '3' -> "16 colors"
        '4' -> "256 colors"
        '5' -> "compressed"
        '6' -> "8 colors, see-through"
        else -> "direct colors"
    }

    /** Style 0 is the original. */
    private fun PageBuilder.picture(texture: GameTexture, style: Int, size: Int, marked: Boolean = false) = ImageView(ui.context).apply {
        contentDescription = "Texture ${texture.width} × ${texture.height}"
        scaleType = ImageView.ScaleType.CENTER
        // Something in between, so that both light and dark pictures stand out.
        background = (ui.tile(if (ui.dark) 0xff39404e.toInt() else 0xffc3c8d4.toInt(), if (marked) ui.blue else Color.TRANSPARENT, 8) as GradientDrawable)
            .apply { if (marked) setStroke(ui.dp(3), ui.blue) }
        val picture = Picture(texture, style, ui.dp(size - 8))
        val known = pictures[picture]
        if (known != null) setImageBitmap(known)
        else scope.launch {
            val bitmap = withContext(Dispatchers.Default) { (if (style == 0) texture.original() else texture.large(style))?.fitted(picture.size) }
                ?: return@launch
            pictures.put(picture, bitmap)
            setImageBitmap(bitmap)
        }
    }

    /** As large as it gets in a square of [size] pixels. All pixels of a small one stay sharp and get the same size. */
    private fun Bitmap.fitted(size: Int): Bitmap {
        val longer = maxOf(width, height)
        val whole = (size + longer - 1) / longer
        val blocks = if (whole > 1) scale(width * whole, height * whole, false) else this
        val factor = size / longer.toFloat()
        return blocks.scale(maxOf(1, (width * factor).roundToInt()), maxOf(1, (height * factor).roundToInt()), true)
            .apply { density = Bitmap.DENSITY_NONE }
    }

    private companion object {
        const val ROWS = 8
    }
}
