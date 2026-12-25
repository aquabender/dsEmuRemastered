package me.magnum.melonds.packs

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import java.util.concurrent.atomic.AtomicInteger
import kotlin.concurrent.thread

/** The native half of [ActivePack], in PackJNI.cpp. A handle must not be used after release. */
internal object NativePack {
    external fun create(): Long
    external fun addTexture(handle: Long, name: String, smooth: Boolean): Boolean
    external fun use(handle: Long)
    external fun awaitRequest(handle: Long): Int
    external fun deliver(handle: Long, image: Int, bitmap: Bitmap?)
    external fun counts(handle: Long): IntArray
    external fun close(handle: Long)
    external fun release(handle: Long)
}

/** An installed pack that the renderer is using. Images are decoded as the game first shows them. */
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
        NativePack.use(handle)
        repeat(LOADERS) { thread(name = "pack-loader-$it", priority = Thread.NORM_PRIORITY - 1) { load() } }
    }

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
            val bitmap = runCatching {
                BitmapFactory.decodeFile(pack.file(pack.manifest.textures[image].file).path, BitmapFactory.Options().apply {
                    inPreferredConfig = Bitmap.Config.ARGB_8888
                    inScaled = false
                })
            }.getOrNull()
            NativePack.deliver(handle, image, bitmap)
            bitmap?.recycle()
        }
        done()
    }

    private fun done() {
        if (users.decrementAndGet() == 0) NativePack.release(handle)
    }

    private companion object {
        const val LOADERS = 2
    }
}
