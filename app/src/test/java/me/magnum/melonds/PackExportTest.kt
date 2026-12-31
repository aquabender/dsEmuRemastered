package me.magnum.melonds

import kotlinx.coroutines.delay
import kotlinx.coroutines.runBlocking
import me.magnum.melonds.packs.GameTexture
import me.magnum.melonds.packs.PackExport
import me.magnum.melonds.packs.PackStore
import me.magnum.melonds.profiles.GameKey
import org.junit.After
import org.junit.Assert.*
import org.junit.Test
import java.awt.image.BufferedImage
import java.io.ByteArrayOutputStream
import java.io.File
import java.nio.file.Files
import java.util.zip.ZipInputStream
import javax.imageio.ImageIO

class PackExportTest {
    private val root = Files.createTempDirectory("export").toFile()
    private val store = PackStore(File(root, "packs"))
    private val game = GameKey("TLTE", "E", 0, "8".repeat(64))
    private val textures = List(9, ::GameTexture)

    @After fun clean() { root.deleteRecursively() }

    private fun id(number: Int) = "f3-8x8-%016x-%016x".format(number, number * 7L)

    private fun png(size: Int, color: Int) = ByteArrayOutputStream().also {
        val image = BufferedImage(size, size, BufferedImage.TYPE_INT_ARGB)
        for (i in 0 until size * size) image.setRGB(i % size, i / size, color or (i * 37 and 0xff))
        ImageIO.write(image, "png", it)
    }.toByteArray()

    private fun draw(number: Int) = PackExport.Files(id(number), png(32, 0xff000000.toInt() or (number shl 16)), png(8, 0xff000000.toInt()))

    private fun write(export: PackExport, progress: (Int) -> Unit = {}): Pair<Int, ByteArray> {
        val file = ByteArrayOutputStream()
        val saved = runBlocking { export.write(textures, file, progress) }
        return saved to file.toByteArray()
    }

    private fun entries(file: ByteArray) = buildMap {
        ZipInputStream(file.inputStream()).use { zip ->
            generateSequence(zip::getNextEntry).forEach { put(it.name, zip.readBytes()) }
        }
    }

    @Test fun theAppTakesItsOwnFile() {
        // The first ones take longest, and the file still has them in the order of the list.
        val seen = mutableListOf<Int>()
        val (saved, file) = write(PackExport(game, "A game") { delay(40L - it.number * 4); draw(it.number) }, seen::add)
        assertEquals(textures.size, saved)
        assertEquals((1..textures.size).toList(), seen)
        val content = entries(file)
        assertEquals(textures.flatMap { listOf("textures/${id(it.number)}.png", "originals/${id(it.number)}.png") } + listOf("pack.json", "READ-ME.txt"),
            content.keys.toList())

        val pack = store.install(file.inputStream(), game)
        assertEquals("A game textures", pack.manifest.name)
        assertEquals("my-textures", pack.manifest.id)
        assertEquals(textures.map { id(it.number) }, pack.manifest.textures.map { it.id })
        for (texture in pack.manifest.textures) assertArrayEquals(content[texture.file], File(pack.folder, texture.file).readBytes())
        assertFalse("Originals are for people only", File(pack.folder, "originals").exists())
        assertThrows(IllegalArgumentException::class.java) { store.install(file.inputStream(), game.copy(revision = 1)) }
    }

    @Test fun aNewerOneTakesThePlaceOfAnOlderOne() {
        repeat(2) { round ->
            val export = PackExport(game, "Round $round") { draw(it.number) }
            store.install(write(export).second.inputStream(), game)
        }
        assertEquals(listOf("Round 1 textures"), store.installed(game).map { it.manifest.name })
    }

    @Test fun aLongTitleIsCut() {
        val pack = store.install(write(PackExport(game, "x".repeat(300)) { draw(it.number) }).second.inputStream(), game)
        assertEquals("x".repeat(60) + " textures", pack.manifest.name)
    }

    @Test fun itStopsAtTheLimitOfAnImport() {
        val each = draw(1).run { image.size + original.size + 600 }
        val (saved, file) = write(PackExport(game, "Much", PackExport.ROOM_FOR_LIST + each * 4L + each / 2) { draw(it.number) })
        assertEquals(4, saved)
        assertTrue(file.size < each * 5)
        // What is on the screens comes first in the list, so that is what remains.
        assertEquals((0..3).map(::id), store.install(file.inputStream(), game).manifest.textures.map { it.id })
    }

    @Test fun itLeavesOutAnImageThatNoImportTakes() {
        val huge = ByteArray((PackStore.MAX_IMAGE + 1).toInt())
        val (saved, file) = write(PackExport(game, "Huge") { if (it.number == 2) PackExport.Files(id(2), huge, png(8, 0)) else draw(it.number) })
        assertEquals(textures.size - 1, saved)
        assertFalse(store.install(file.inputStream(), game).manifest.textures.any { it.id == id(2) })
    }

    @Test fun itFailsWhenTheGameEnds() {
        val error = assertThrows(IllegalArgumentException::class.java) {
            write(PackExport(game, "Gone") { require(it.number < 5) { "The game has ended" }; draw(it.number) })
        }
        assertEquals("The game has ended", error.message)
    }
}
