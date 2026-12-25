package me.magnum.melonds.packs

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.ImageDecoder
import android.os.Build
import java.io.File
import java.util.concurrent.atomic.AtomicInteger
import kotlin.concurrent.thread

/** The native half of [ActivePack], in PackJNI.cpp. A handle must not be used after release. */
internal object NativePack {
    external fun create(): Long
    external fun addTexture(handle: Long, name: String, smooth: Boolean): Boolean
    external fun addFont(handle: Long, source: Bitmap, redrawn: Bitmap, scale: Int, cells: IntArray): Boolean
    external fun use(handle: Long)
    external fun awaitRequest(handle: Long): Int
    external fun deliver(handle: Long, image: Int, bitmap: Bitmap?)
    external fun counts(handle: Long): IntArray
    external fun close(handle: Long)
    external fun release(handle: Long)
}

/** An installed pack for the renderer. Textures are decoded as the game first shows them. */
class ActivePack(private val pack: InstalledPack) {
    class Counts(val seen: Int, val textures: Int, val letters: Int)

    private val handle = NativePack.create()
    // The loaders and this object share the handle. Whoever finishes last frees it.
    private val users = AtomicInteger(1 + LOADERS)
    private var closed = false

    val name get() = pack.manifest.name

    init {
        // The renderer knows images by their position in this list.
        for (texture in pack.manifest.textures) NativePack.addTexture(handle, texture.id, texture.smooth)
        repeat(LOADERS) { thread(name = "pack-loader-$it", priority = Thread.NORM_PRIORITY - 1) { load() } }
    }

    /** Letters are needed all at once, so this comes before [use]. It takes a moment. */
    fun loadFonts() {
        for (font in pack.manifest.fonts) runCatching {
            // A font that cannot be read leaves the game's own letters in place.
            val sheets = listOf(font.source, font.image).map { requireNotNull(decode(pack.file(it))) }
            val cells = font.glyphs.flatMap { listOf(it.x, it.y, it.w, it.h) }.toIntArray()
            NativePack.addFont(handle, sheets[0], sheets[1], font.scale, cells)
            sheets.forEach { it.recycle() }
        }
    }

    fun use() = NativePack.use(handle)

    fun counts(): Counts? = if (closed) null else NativePack.counts(handle).let { Counts(it[0], it[1], it[2]) }

    fun close() {
        if (closed) return
        closed = true
        NativePack.close(handle)
        done()
    }

    private fun load() {
        while (true) {
            val image = NativePack.awaitRequest(handle)
            if (image < 0) break
            // Without a usable image the game keeps its original art.
            val bitmap = runCatching { decode(pack.file(pack.manifest.textures[image].file)) }.getOrNull()
            NativePack.deliver(handle, image, bitmap)
            bitmap?.recycle()
        }
        done()
    }

    private fun decode(file: File): Bitmap? {
        // ImageDecoder fails on damaged files. BitmapFactory returns whatever it could read.
        val bitmap = if (Build.VERSION.SDK_INT >= 28) {
            ImageDecoder.decodeBitmap(ImageDecoder.createSource(file)) { decoder, _, _ ->
                decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
            }
        } else {
            BitmapFactory.decodeFile(file.path, BitmapFactory.Options().apply { inScaled = false })
        }
        // Images with 16 bits per channel arrive in a wider format.
        return if (bitmap == null || bitmap.config == Bitmap.Config.ARGB_8888) bitmap
        else bitmap.copy(Bitmap.Config.ARGB_8888, false).also { bitmap.recycle() }
    }

    private fun done() {
        if (users.decrementAndGet() == 0) NativePack.release(handle)
    }

    private companion object {
        const val LOADERS = 2
    }
}
