package me.magnum.melonds.packs

import android.content.Context
import android.graphics.Bitmap
import android.net.Uri
import android.provider.DocumentsContract
import android.widget.Toast
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.NonCancellable
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.async
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.asFlow
import kotlinx.coroutines.flow.buffer
import kotlinx.coroutines.flow.filter
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.flow.takeWhile
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import kotlinx.serialization.json.Json
import me.magnum.melonds.profiles.GameKey
import java.io.ByteArrayOutputStream
import java.io.OutputStream
import java.util.zip.CRC32
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

/**
 * Writes textures of a game as an HD pack that works at once: every image is four times as large. The original of each
 * lies beside them for somebody who wants to paint it again. An import takes only what pack.json names.
 */
internal class PackExport(private val game: GameKey, title: String, private val style: Int) {
    private class Files(val id: String, val image: ByteArray, val original: ByteArray)

    private val name = "${title.take(60)} textures"
    private val large = Mutex()

    /** Returns how many textures it has written. The rest would make the file larger than an import allows. */
    suspend fun write(textures: List<GameTexture>, output: OutputStream, progress: (Int) -> Unit): Int = coroutineScope {
        val named = mutableListOf<PackManifest.Texture>()
        var room = PackStore.MAX_ZIP - ROOM_FOR_LIST
        val workers = Dispatchers.Default.limitedParallelism(WORKERS)
        ZipOutputStream(output.buffered()).use { zip ->
            // Images are packed already, so the zip only holds everything together.
            zip.setMethod(ZipOutputStream.STORED)
            fun file(name: String, content: ByteArray) {
                val entry = ZipEntry(name)
                entry.size = content.size.toLong()
                entry.compressedSize = entry.size
                entry.crc = CRC32().apply { update(content) }.value
                zip.putNextEntry(entry)
                zip.write(content)
                zip.closeEntry()
            }
            val drawn = textures.asFlow().map { async(workers) { draw(it) } }.buffer(WORKERS).map { it.await() }
            drawn.filter { it.image.size <= PackStore.MAX_IMAGE }.takeWhile {
                room -= it.image.size + it.original.size + ROOM_FOR_NAMES
                room >= 0
            }.collect { files ->
                file("textures/${files.id}.png", files.image)
                file("originals/${files.id}.png", files.original)
                named += PackManifest.Texture(files.id, "textures/${files.id}.png")
                progress(named.size)
            }
            val manifest = PackManifest("twinleaf-pack", 1, ID, name, game = game, textures = named).validated(game)
            file("pack.json", JSON.encodeToString(PackManifest.serializer(), manifest).encodeToByteArray())
            file("READ-ME.txt", NOTE.encodeToByteArray())
        }
        named.size
    }

    private suspend fun draw(texture: GameTexture): Files {
        // One of these takes a few hundred megabytes for a moment.
        if (texture.width * texture.height > 256 * 256) return large.withLock { files(texture) }
        return files(texture)
    }

    private fun files(texture: GameTexture): Files {
        val images = listOf(texture.large(style), texture.original(exact = true)).map { bitmap ->
            // Another game has started, and the list is empty.
            requireNotNull(bitmap) { "The game has ended" }
            ByteArrayOutputStream().also {
                check(bitmap.compress(Bitmap.CompressFormat.PNG, 100, it))
                bitmap.recycle()
            }.toByteArray()
        }
        return Files(texture.id, images[0], images[1])
    }

    /** What the menu shows. [done] of [all] textures are written, or else [news] says how it went. */
    class State(val done: Int = 0, val all: Int = 0, val news: String? = null) {
        val running get() = all > 0
    }

    companion object {
        /** A new export takes the place of an older one if both are imported. */
        private const val ID = "my-textures"
        private const val WORKERS = 3
        private const val ROOM_FOR_LIST = 16L shl 20
        /** The names of both files stand in the zip twice. */
        private const val ROOM_FOR_NAMES = 600
        private val JSON = Json { prettyPrint = true }
        private val NOTE = """
            The 3D textures of this game, saved by Twinleaf DS.

            textures   Four times as large. The game shows these when you import this zip in the Packs tab.
            originals  The same pictures as the game has them. The app ignores this folder.
            pack.json  Says which image belongs to which texture.

            To make your own pack, paint over the images in "textures" and keep their names. They can have any size up
            to 4096 pixels a side. Leave out what you do not change: delete the file and its line in pack.json. Then zip
            everything again.

            The pictures belong to the makers of the game. Only share what you have drawn yourself.
        """.trimIndent().replace("\n", "\r\n") + "\r\n"

        val state = MutableStateFlow(State())

        // It goes on when the menu closes, and also when the game does.
        private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main)
        private var job: Job? = null

        fun start(context: Context, file: Uri, export: PackExport, textures: List<GameTexture>) {
            if (state.value.running) return
            val app = context.applicationContext
            state.value = State(0, textures.size)
            job = scope.launch {
                val news = try {
                    val saved = withContext(Dispatchers.IO) {
                        requireNotNull(app.contentResolver.openOutputStream(file, "wt")) { "Cannot write this file" }
                            .use { output -> export.write(textures, output) { state.value = State(it, textures.size) } }
                    }
                    (if (saved < textures.size) "$saved of ${count(textures.size)} saved, as many as fit in one pack" else "${count(saved)} saved") +
                        ". Import the file under Packs to see them in the game"
                } catch (error: Exception) {
                    // A part of a pack is of no use to anybody.
                    withContext(NonCancellable + Dispatchers.IO) {
                        runCatching { DocumentsContract.deleteDocument(app.contentResolver, file) }
                    }
                    if (error is CancellationException) null else "Not saved: ${error.message?.take(100)}"
                }
                state.value = State(news = news)
                // Nobody watches it in the tab.
                if (news != null && state.subscriptionCount.value == 0) Toast.makeText(app, news, Toast.LENGTH_LONG).show()
            }
        }

        fun cancel() {
            job?.cancel()
        }

        fun count(textures: Int) = if (textures == 1) "1 texture" else "$textures textures"
    }
}
