package me.magnum.melonds.profiles

import android.content.Context
import androidx.core.content.edit
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.withContext
import me.magnum.melonds.common.romprocessors.RomFileProcessorFactory
import me.magnum.melonds.domain.model.rom.Rom
import javax.inject.Inject

class ProfileStore @Inject constructor(private val processors: RomFileProcessorFactory) {
    private fun prefs(context: Context) = context.getSharedPreferences("game_profiles", Context.MODE_PRIVATE)

    suspend fun identify(context: Context, rom: Rom) = withContext(Dispatchers.IO) {
        val uri = processors.getFileRomProcessorForDocument(rom.uri)?.getRealRomUri(rom)
            ?: error("Cannot open ROM")
        val job = currentCoroutineContext()
        requireNotNull(context.contentResolver.openInputStream(uri)).buffered().use { input ->
            input.mark(Widescreen.HEADER)
            val version = Widescreen.version(input)
            input.reset()
            GameIdentity(GameKey.read(input) { job.ensureActive() }, version, version?.let { Widescreen.find(context, it) })
        }
    }

    fun read(context: Context, key: GameKey): GameProfile? =
        prefs(context).getString(key.sha256, null)?.let { GameProfile.decode(it, key) }

    fun save(context: Context, key: GameKey, profile: GameProfile?) {
        val encoded = profile?.validated(key)?.encode()
        prefs(context).edit { putString(key.sha256, encoded) }
    }
}
