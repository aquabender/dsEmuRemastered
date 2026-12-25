package me.magnum.melonds.packs

import android.content.Context
import dagger.hilt.android.qualifiers.ApplicationContext
import me.magnum.melonds.profiles.GameKey
import java.io.DataInputStream
import java.io.File
import java.io.IOException
import java.io.InputStream
import java.util.zip.CRC32
import java.util.zip.ZipFile
import javax.inject.Inject
import javax.inject.Singleton

/** Names a pack for one exact game build. */
data class PackRef(val game: GameKey, val id: String)

class InstalledPack(val manifest: PackManifest, val folder: File) {
    fun file(name: String) = File(folder, name)
}

/**
 * Packs live in app storage as packs/(game sha256)/(pack id). A pack only becomes visible there
 * after all of it passed the checks, so a refused or interrupted import changes nothing.
 */
@Singleton
class PackStore(private val root: File) {
    @Inject constructor(@ApplicationContext context: Context) : this(File(context.filesDir, "packs"))

    /** Changes whenever a pack is installed or removed, so a running game can reload it. */
    @Volatile var revision = 0
        private set

    // Large manifests take a moment to read, and menus ask often.
    @Volatile private var listed: Triple<GameKey, Int, List<InstalledPack>>? = null

    fun installed(game: GameKey): List<InstalledPack> {
        val current = revision
        listed?.let { (key, seen, packs) -> if (key == game && seen == current) return packs }
        return folder(game).listFiles().orEmpty().sorted().mapNotNull { read(game, it) }
            .also { listed = Triple(game, current, it) }
    }

    fun find(ref: PackRef): InstalledPack? = installed(ref.game).find { it.manifest.id == ref.id }

    @Synchronized
    fun remove(ref: PackRef) {
        find(ref)?.folder?.deleteRecursively()
        revision++
    }

    @Synchronized
    fun install(input: InputStream, game: GameKey, checkActive: () -> Unit = {}): InstalledPack {
        val archive = File(root, ".import.zip")
        val staging = File(root, ".import")
        val replaced = File(root, ".replaced")
        fun clean() = listOf(archive, staging, replaced).forEach { it.deleteRecursively() }
        clean()
        try {
            if (!staging.mkdirs()) throw IOException("No room in app storage")
            copy(input, archive, MAX_ZIP, "The zip is larger than 512 MB", checkActive)
            val manifest = ZipFile(archive).use { zip ->
                // Zipping a folder puts everything one level down. Accept that too.
                val index = zip.getEntry(INDEX) ?: zip.entries().asSequence().filter {
                    it.name.endsWith("/$INDEX") && it.name.count { c -> c == '/' } == 1
                }.singleOrNull() ?: throw IOException("There is no pack.json in this zip")
                val prefix = index.name.removeSuffix(INDEX)
                val text = File(staging, INDEX)
                copy(zip.getInputStream(index), text, MAX_INDEX, "pack.json is larger than 8 MB", checkActive)
                val manifest = PackManifest.decode(text.readBytes().decodeToString(throwOnInvalidSequence = true), game)

                var room = MAX_UNPACKED
                for (name in manifest.files) {
                    val entry = zip.getEntry(prefix + name)?.takeIf { !it.isDirectory } ?: throw IOException("Missing file: $name")
                    val file = File(staging, name)
                    file.parentFile?.mkdirs()
                    room -= copy(zip.getInputStream(entry), file, minOf(MAX_IMAGE, room), "Images are too large", checkActive)
                }
                manifest
            }
            check(manifest, staging)

            val target = File(folder(game), manifest.id)
            target.parentFile?.mkdirs()
            if (target.exists() && !target.renameTo(replaced)) throw IOException("The installed copy is in use")
            if (!staging.renameTo(target)) {
                replaced.renameTo(target)
                throw IOException("Could not store the pack")
            }
            revision++
            return InstalledPack(manifest, target)
        } finally {
            clean()
        }
    }

    private fun folder(game: GameKey) = File(root, game.sha256)

    private fun read(game: GameKey, folder: File): InstalledPack? = runCatching {
        val index = File(folder, INDEX)
        require(index.length() <= MAX_INDEX)
        InstalledPack(PackManifest.decode(index.readText(), game), folder).takeIf { it.manifest.id == folder.name }
    }.getOrNull()

    /** Reads every image, so nothing oversized, damaged or mislabeled reaches a decoder. */
    private fun check(manifest: PackManifest, folder: File) {
        val sizes = manifest.files.associateWith { name ->
            val size = pngSize(File(folder, name)) ?: throw IOException("Not an intact PNG image: $name")
            require(size.first in 1..PackManifest.MAX_SIDE && size.second in 1..PackManifest.MAX_SIDE) {
                "Larger than ${PackManifest.MAX_SIDE} pixels: $name"
            }
            size
        }
        for (font in manifest.fonts) {
            val (width, height) = sizes.getValue(font.source)
            require(sizes.getValue(font.image) == Pair(width * font.scale, height * font.scale)) {
                "${font.image} must be ${font.scale} times the size of ${font.source}"
            }
            require(font.glyphs.all { it.x + it.w <= width && it.y + it.h <= height }) { "A glyph lies outside ${font.source}" }
        }
    }

    private fun copy(input: InputStream, output: File, limit: Long, message: String, checkActive: () -> Unit): Long {
        var total = 0L
        val bytes = ByteArray(65536)
        input.use { from ->
            output.outputStream().use { to ->
                while (true) {
                    checkActive()
                    val count = from.read(bytes)
                    if (count < 0) break
                    total += count
                    // Sizes stored in a zip can lie, so only real bytes count.
                    if (total > limit) throw IOException(message)
                    to.write(bytes, 0, count)
                }
            }
        }
        return total
    }

    companion object {
        private const val INDEX = "pack.json"
        private const val MAX_ZIP = 512L shl 20
        private const val MAX_UNPACKED = 1L shl 30
        private const val MAX_IMAGE = 32L shl 20
        private const val MAX_INDEX = 8L shl 20

        /**
         * The size of an intact PNG, or null for anything else. Android decodes a damaged file into
         * a partly transparent picture, so this checks the checksum of every chunk instead.
         */
        fun pngSize(file: File): Pair<Int, Int>? = runCatching {
            DataInputStream(file.inputStream().buffered(65536)).use(::readPng)
        }.getOrNull()

        private fun readPng(input: DataInputStream): Pair<Int, Int>? {
            require(input.readLong() == 0x89504E470D0A1A0AuL.toLong())
            val bytes = ByteArray(65536)
            val checksum = CRC32()
            var size: Pair<Int, Int>? = null
            while (true) {
                var left = input.readInt()
                require(left >= 0)
                input.readFully(bytes, 0, 4)
                val type = String(bytes, 0, 4, Charsets.US_ASCII)
                require(size != null || type == "IHDR" && left == 13)
                checksum.reset()
                checksum.update(bytes, 0, 4)
                while (left > 0) {
                    val count = minOf(left, bytes.size)
                    input.readFully(bytes, 0, count)
                    checksum.update(bytes, 0, count)
                    if (size == null) DataInputStream(bytes.inputStream()).let { size = Pair(it.readInt(), it.readInt()) }
                    left -= count
                }
                require(input.readInt() == checksum.value.toInt())
                if (type == "IEND") return size
            }
        }
    }
}
