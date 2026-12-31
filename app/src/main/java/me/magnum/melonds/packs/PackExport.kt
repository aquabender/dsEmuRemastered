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
internal class PackExport(
    private val game: GameKey,
    title: String,
    private val limit: Long = PackStore.MAX_ZIP,
    private val draw: suspend (GameTexture) -> Files,
) {
    /** Both images of a texture as PNG files. */
    class Files(val id: String, val image: ByteArray, val original: ByteArray)

    private val name = "${title.take(60)} textures"

    /** Returns how many textures it has written. The rest would make the file larger than an import allows. */
    suspend fun write(textures: List<GameTexture>, output: OutputStream, progress: (Int) -> Unit): Int = coroutineScope {
        val named = mutableListOf<PackManifest.Texture>()
        var room = limit - ROOM_FOR_LIST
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

    /** What the menu shows. [done] of [all] textures are written, or else [news] says how it went. */
    class State(val done: Int = 0, val all: Int = 0, val news: String? = null) {
        val running get() = all > 0
    }

    companion object {
        /** A new export takes the place of an older one if both are imported. */
        private const val ID = "my-textures"
        private const val WORKERS = 3
        /** For pack.json and the note. A pack can name 16384 textures. */
        const val ROOM_FOR_LIST = 4L shl 20
        /** The names of both files stand in the zip twice. */
        private const val ROOM_FOR_NAMES = 600
        private val JSON = Json { prettyPrint = true }
        private val NOTE = """
            The 3D textures of this game, saved by Twinleaf DS.

            textures   Four times as large. The game shows these when you import this zip in the Packs tab.
            originals  The same pictures as the game has them. The app ignores this folder.
            pack.json  Says which image belongs to which texture.

            To make your own pack, paint over the images in "textures" and keep their names. They can have any size up
            to 4096 pixels a side. If you do not want to replace a texture, delete its image and its entry in pack.json.
            An entry with "filter": "pixel" keeps hard pixels. Then zip everything again.

            The pictures belong to the makers of the game. Only share what you have drawn yourself.
        """.trimIndent().replace("\n", "\r\n") + "\r\n"

        val state = MutableStateFlow(State())

        // It goes on when the menu closes, and also when the game does.
        private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main)
        private var job: Job? = null

        /** [write] fills the open file, tells how many of [all] textures are in it, and returns that number at the end. */
        fun start(context: Context, file: Uri, all: Int, write: suspend (OutputStream, (Int) -> Unit) -> Int) {
            if (state.value.running) return
            val app = context.applicationContext
            state.value = State(0, all)
            job = scope.launch {
                val news = try {
                    val saved = withContext(Dispatchers.IO) {
                        requireNotNull(app.contentResolver.openOutputStream(file, "wt")) { "Cannot write this file" }
                            .use { output -> write(output) { state.value = State(it, all) } }
                    }
                    (if (saved < all) "$saved of ${count(all)} saved, as many as fit in one pack" else "${count(saved)} saved") +
                        ". Import the file under Packs to see them in the game"
                } catch (error: Throwable) {  // also when no memory is left
                    // A part of a pack is of no use to anybody. This job may be cancelled, so another one deletes it.
                    scope.launch(Dispatchers.IO) { runCatching { DocumentsContract.deleteDocument(app.contentResolver, file) } }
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

/** Draws the images of an export. The [style] is that of the filter behind Graphics → Textures. */
internal class PackPainter(private val style: Int) {
    private val large = Mutex()

    suspend fun draw(texture: GameTexture): PackExport.Files {
        // One of these takes a few hundred megabytes for a moment.
        if (texture.width * texture.height > 256 * 256) return large.withLock { files(texture) }
        return files(texture)
    }

    private fun files(texture: GameTexture) =
        PackExport.Files(texture.id, png(texture.large(style)), png(texture.original(exact = true)))

    private fun png(bitmap: Bitmap?): ByteArray {
        // Another game has started, and the list is empty.
        requireNotNull(bitmap) { "The game has ended" }
        val file = ByteArrayOutputStream()
        check(bitmap.compress(Bitmap.CompressFormat.PNG, 100, file))
        bitmap.recycle()
        return file.toByteArray()
    }
}
