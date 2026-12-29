package me.magnum.melonds.profiles

import android.content.Context
import android.net.Uri
import androidx.core.content.edit
import androidx.documentfile.provider.DocumentFile
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.withContext
import me.magnum.melonds.common.romprocessors.RomFileProcessorFactory
import me.magnum.melonds.domain.model.rom.Rom
import java.util.concurrent.ConcurrentHashMap
import javax.inject.Inject
import javax.inject.Singleton

@Singleton
class ProfileStore @Inject constructor(private val processors: RomFileProcessorFactory) {
    private fun prefs(context: Context) = context.getSharedPreferences("game_profiles", Context.MODE_PRIVATE)
    /** What only a running game can tell. The app finds it out again each time. */
    private fun facts(context: Context) = context.getSharedPreferences("game_facts", Context.MODE_PRIVATE)

    /** What was in a file of [size] bytes from [date]. */
    private class Known(val size: Long, val date: Long, val game: GameIdentity)

    private val games = ConcurrentHashMap<Uri, Known>()
    private val carts = ConcurrentHashMap<Uri, CartInfo>()

    /** Reads the whole file. The result counts as long as the app runs and the file stays the same. */
    suspend fun identify(context: Context, rom: Rom): GameIdentity = withContext(Dispatchers.IO) {
        val file = DocumentFile.fromSingleUri(context, rom.uri)
        val size = file?.length() ?: 0
        val date = file?.lastModified() ?: 0
        games[rom.uri]?.takeIf { it.size == size && it.date == date }?.let { return@withContext it.game }
        read(context, rom).also { game ->
            // Without its date nobody can tell later if it still is the same file.
            if (size > 0 && date > 0) games[rom.uri] = Known(size, date, game)
            game.cart?.let { carts[rom.uri] = it }
        }
    }

    private suspend fun read(context: Context, rom: Rom): GameIdentity {
        val uri = processors.getFileRomProcessorForDocument(rom.uri)?.getRealRomUri(rom)
            ?: error("Cannot open ROM")
        val job = currentCoroutineContext()
        return requireNotNull(context.contentResolver.openInputStream(uri)).buffered().use { input ->
            input.mark(Widescreen.HEADER)
            val version = Widescreen.version(input)
            input.reset()
            val cart = CartInfo.read(input)
            input.reset()
            GameIdentity(GameKey.read(input) { job.ensureActive() }, version, version?.let { Widescreen.find(context, it) }, cart)
        }
    }

    /** What [cart] or [identify] have already found out. */
    fun knownCart(rom: Rom): CartInfo? = carts[rom.uri]

    /** Only for a plain game file. The header of a packed one would cost as much as the whole game. */
    suspend fun cart(context: Context, rom: Rom): CartInfo? = knownCart(rom) ?: withContext(Dispatchers.IO) {
        if (!rom.fileName.endsWith(".nds", ignoreCase = true)) return@withContext null
        runCatching { context.contentResolver.openInputStream(rom.uri)?.use(CartInfo::read) }.getOrNull()?.also { carts[rom.uri] = it }
    }

    /** How many letters of a game the app can draw again, or null if the game never ran long enough to find out. */
    fun letters(context: Context, key: GameKey): Int? = facts(context).getInt(LETTERS + key.sha256, -1).takeIf { it >= 0 }

    fun saveLetters(context: Context, key: GameKey, count: Int) {
        if (letters(context, key) != count) facts(context).edit { putInt(LETTERS + key.sha256, count) }
    }

    fun read(context: Context, key: GameKey): GameProfile? =
        prefs(context).getString(key.sha256, null)?.let { GameProfile.decode(it, key) }

    fun save(context: Context, key: GameKey, profile: GameProfile?) {
        val encoded = profile?.validated(key)?.encode()
        prefs(context).edit { putString(key.sha256, encoded) }
    }

    private companion object {
        const val LETTERS = "letters:"
    }
}
