package me.magnum.melonds

import me.magnum.melonds.packs.PackManifest
import me.magnum.melonds.packs.PackRef
import me.magnum.melonds.packs.PackStore
import me.magnum.melonds.profiles.GameKey
import org.junit.After
import org.junit.Assert.*
import org.junit.Test
import java.io.ByteArrayOutputStream
import java.io.DataOutputStream
import java.io.File
import java.nio.file.Files
import java.util.zip.CRC32
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

class PackStoreTest {
    private val root = Files.createTempDirectory("packs").toFile()
    private val store = PackStore(File(root, "packs"))
    private val game = GameKey("TLTE", "E", 0, "8".repeat(64))
    private val brick = "f3-64x64-fcef6b06ba426f84-3fad723e165474db"

    @After fun clean() { root.deleteRecursively() }

    /** The store checks headers and checksums. Decoding is the loader's job. */
    private fun png(width: Int = 512, height: Int = 512) = ByteArrayOutputStream().also {
        val out = DataOutputStream(it)
        fun chunk(type: String, write: DataOutputStream.() -> Unit = {}) {
            val body = ByteArrayOutputStream().also { DataOutputStream(it).write() }.toByteArray()
            out.writeInt(body.size)
            val covered = type.encodeToByteArray() + body
            out.write(covered)
            out.writeInt(CRC32().apply { update(covered) }.value.toInt())
        }
        out.writeLong(0x89504E470D0A1A0AuL.toLong())
        chunk("IHDR") { writeInt(width); writeInt(height); write(byteArrayOf(8, 6, 0, 0, 0)) }
        chunk("IDAT") { write(ByteArray(70000)) }
        chunk("IEND")
    }.toByteArray()

    private fun manifest(
        textures: String = """{"id":"$brick","file":"textures/brick.png"}""",
        fonts: String = "", sha: String = game.sha256, id: String = "test-pack", extra: String = "",
    ) = """{"format":"twinleaf-pack","version":1,"id":"$id","name":"Test",$extra
        "game":{"code":"TLTE","region":"E","revision":0,"sha256":"$sha"},
        "textures":[$textures],"fonts":[$fonts]}"""

    private fun zip(vararg files: Pair<String, ByteArray>) = ByteArrayOutputStream().also { out ->
        ZipOutputStream(out).use { zip ->
            for ((name, data) in files) {
                zip.putNextEntry(ZipEntry(name))
                zip.write(data)
            }
        }
    }.toByteArray()

    private fun pack(text: String = manifest(), vararg more: Pair<String, ByteArray>) =
        zip("pack.json" to text.encodeToByteArray(), "textures/brick.png" to png(), *more)

    private fun refused(data: ByteArray, reason: String) {
        val error = runCatching { store.install(data.inputStream(), game) }.exceptionOrNull()
        assertNotNull("accepted: $reason", error)
        assertTrue("$error", error!!.message.orEmpty().contains(reason))
        assertEquals("a refused import left something behind", emptyList<String>(),
            File(root, "packs").list().orEmpty().toList())
    }

    @Test fun installsFindsReplacesAndRemoves() {
        val first = store.install(pack(more = arrayOf("readme.txt" to ByteArray(9), "textures/other.png" to png())).inputStream(), game)
        assertEquals(listOf("pack.json", "textures"), first.folder.list()!!.sorted())
        assertEquals(listOf("brick.png"), File(first.folder, "textures").list()!!.toList())
        assertEquals(listOf("test-pack"), store.installed(game).map { it.manifest.id })
        assertNull(store.find(PackRef(game, "other")))
        assertNull(store.find(PackRef(game.copy(sha256 = "7".repeat(64)), "test-pack")))

        // Reinstalling swaps every file, and running games can tell.
        val before = store.revision
        store.install(pack(manifest("""{"id":"$brick","file":"b.png","filter":"pixel"}"""), "b.png" to png(8, 8)).inputStream(), game)
        val second = store.find(PackRef(game, "test-pack"))!!
        assertFalse(second.manifest.textures.single().smooth)
        assertEquals(listOf("b.png", "pack.json"), second.folder.list()!!.sorted())
        assertNotEquals(before, store.revision)
        store.remove(PackRef(game, "test-pack"))
        assertEquals(0, store.installed(game).size)
    }

    @Test fun acceptsAZippedFolder() {
        store.install(zip("My pack/pack.json" to manifest().encodeToByteArray(), "My pack/textures/brick.png" to png()).inputStream(), game)
        assertEquals(1, store.installed(game).size)
    }

    @Test fun requiresTheExactGame() {
        refused(pack(manifest(sha = "7".repeat(64))), "different game")
        val good = store.install(pack().inputStream(), game)
        // A pack moved under another game stays unusable there.
        val other = game.copy(sha256 = "6".repeat(64))
        good.folder.copyRecursively(File(root, "packs/${other.sha256}/test-pack"))
        assertEquals(0, store.installed(other).size)
    }

    @Test fun refusesUnsafeOrBrokenPacks() {
        refused("not a zip".encodeToByteArray(), "")
        refused(zip("textures/brick.png" to png()), "no pack.json")
        refused(zip("pack.json" to manifest().encodeToByteArray()), "Missing file")
        for (name in listOf("../brick.png", "/etc/brick.png", "a/../../b.png", "a//b.png", ".hidden.png", "C:/b.png", "a\\\\b.png", "run.sh", "b.png/")) {
            refused(pack(manifest("""{"id":"$brick","file":"$name"}""")), "Invalid file name")
        }
        // Cut short, one flipped bit, or not a PNG at all.
        val image = png()
        val flipped = image.copyOf().also { it[4000] = 1 }
        for (bad in listOf(image.copyOf(image.size - 20), image.copyOf(image.size / 2), flipped, "GIF89a".encodeToByteArray(), ByteArray(0))) {
            refused(pack(manifest("""{"id":"$brick","file":"b.png"}"""), "b.png" to bad), "Not an intact PNG")
        }
        refused(pack(manifest("""{"id":"$brick","file":"b.png"}"""), "b.png" to png(4097, 8)), "Larger than")
        refused(pack(manifest("""{"id":"$brick","file":"b.png"},{"id":"$brick","file":"textures/brick.png"}"""), "b.png" to png()), "twice")
        refused(pack(manifest(id = "../up")), "Invalid pack id")
        refused(pack(manifest(extra = """"script":"x",""")), "")
        refused(pack(manifest(textures = "")), "empty")
    }

    @Test fun limitsCountRealBytes() {
        val huge = ByteArray(33 shl 20).also { png().copyInto(it) }
        val data = pack(manifest("""{"id":"$brick","file":"b.png"}"""), "b.png" to huge)
        // Highly compressible, so the zip itself is small.
        assertTrue(data.size < 1 shl 20)
        refused(data, "too large")
    }

    @Test fun textureIdsAreStrict() {
        val good = listOf(brick, "f3z-8x1024-fcef6b06ba426f84-any", "f7-64x64-fcef6b06ba426f84-none", "f5-8x8-fcef6b06ba426f84-0000000000000000")
        for (id in good) assertEquals(1, PackManifest.decode(manifest("""{"id":"$id","file":"b.png"}"""), game).textures.size)
        for (id in listOf("", "f0-8x8-fcef6b06ba426f84-any", "f1z-8x8-fcef6b06ba426f84-any", "f3-9x8-fcef6b06ba426f84-any",
            "f3-8x8-FCEF6B06BA426F84-any", "f3-8x8-fcef6b06ba426f84-none", "f7-8x8-fcef6b06ba426f84-any", "$brick ", "f3-8x8-fcef6b06ba426f8-any")) {
            assertTrue(id, runCatching { PackManifest.decode(manifest("""{"id":"$id","file":"b.png"}"""), game) }.isFailure)
        }
    }

    @Test fun fontSheetsMustMatch() {
        fun font(x: Int = 0, scale: Int = 8) = manifest("", """{"id":"sans","source":"s.png","image":"h.png","scale":$scale,
            "glyphs":[{"char":"A","x":$x,"y":0,"w":7,"h":11}]}""")
        fun build(text: String, hd: ByteArray = png(512, 128)) = zip("pack.json" to text.encodeToByteArray(), "s.png" to png(64, 16), "h.png" to hd)
        store.install(build(font()).inputStream(), game)
        store.remove(PackRef(game, "test-pack"))
        File(root, "packs").deleteRecursively()
        refused(build(font(), png(256, 128)), "must be 8 times")
        refused(build(font(x = 58)), "outside")
        refused(build(font(scale = 1)), "scale")
    }
}
