package me.magnum.melonds.impl

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.net.Uri
import dagger.hilt.android.qualifiers.ApplicationContext
import kotlinx.coroutines.flow.MutableSharedFlow
import me.magnum.melonds.domain.model.SaveStateSlot
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.ui.emulator.render.SceneCamera
import java.io.File
import javax.inject.Inject

/** Nobody finds half a picture there, even if the app ends in between. */
internal fun Bitmap.storeAt(file: File) {
    file.parentFile?.mkdirs()
    val next = File(file.path + ".new")
    next.outputStream().use { compress(Bitmap.CompressFormat.JPEG, 90, it) }
    next.renameTo(file)
}

/** The last scene of each game, and those of its states. They are only on this device. */
class SceneStore @Inject constructor(
    @ApplicationContext private val context: Context,
    private val states: SaveStateScreenshotProvider,
) {
    private fun file(rom: Rom) = File(File(context.filesDir, "scenes"), "${rom.uri.hashCode()}.jpg")

    fun save(rom: Rom, scene: Bitmap) = scene.storeAt(file(rom))

    /** The last scene, or the better half of the newest picture that a state has. At least [width] pixels wide if it can be. */
    fun load(rom: Rom, width: Int): Bitmap? {
        val scene = file(rom)
        val state = states.getNewestScreenshot(rom)
        if (scene.isFile && (state == null || scene.lastModified() + LATER > state.lastModified())) read(scene, width)?.let { return it }
        return state?.let(::betterHalf)
    }

    /** What a [state] of [rom] shows. One of an older build only has the small picture of both screens. */
    fun load(rom: Rom, state: SaveStateSlot, width: Int): Bitmap? {
        val scene = states.getSceneFile(rom, state)
        val saved = state.lastUsedDate?.time ?: 0
        // An older build would have replaced the state, but not this picture.
        if (scene.isFile && scene.lastModified() + LATER > saved) read(scene, width)?.let { return it }
        return state.screenshot?.path?.let { betterHalf(File(it)) }
    }

    /** The touch screen in the small picture of a [state]. */
    fun loadTouchScreen(state: SaveStateSlot): Bitmap? =
        state.screenshot?.path?.let { read(File(it), 0) }?.let { Bitmap.createBitmap(it, 0, it.height / 2, it.width, it.height / 2) }

    private fun betterHalf(screenshot: File): Bitmap? {
        val both = read(screenshot, 0) ?: return null
        val halves = listOf(0, both.height / 2).map { Bitmap.createBitmap(both, 0, it, both.width, both.height / 2) }
        return halves.maxBy { SceneCamera.variety(it) }
    }

    /** Changes with every new picture of [rom]. */
    fun version(rom: Rom) = maxOf(file(rom).lastModified(), states.getNewestScreenshot(rom)?.lastModified() ?: 0)

    private fun read(file: File, width: Int): Bitmap? {
        val options = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        BitmapFactory.decodeFile(file.path, options)
        var sample = 1
        while (width > 0 && options.outWidth / (2 * sample) >= width) sample *= 2
        return BitmapFactory.decodeFile(file.path, BitmapFactory.Options().apply { inSampleSize = sample })
    }

    /** Something about the last scene or the place of [rom] is new. */
    fun tell(rom: Rom) = changes.tryEmit(rom.uri)

    companion object {
        val changes = MutableSharedFlow<Uri>(extraBufferCapacity = 16)

        /** The scene and the picture of its state are of the same moment, but not stored at the same one. */
        private const val LATER = 60_000L
    }
}
