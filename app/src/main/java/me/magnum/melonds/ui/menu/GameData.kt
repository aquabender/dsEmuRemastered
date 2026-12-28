package me.magnum.melonds.ui.menu

import android.graphics.Bitmap
import android.net.Uri
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.withContext
import me.magnum.melonds.common.Permission
import me.magnum.melonds.common.UriPermissionManager
import me.magnum.melonds.common.romprocessors.RomFileProcessorFactory
import me.magnum.melonds.domain.model.Cheat
import me.magnum.melonds.domain.model.CheatFolder
import me.magnum.melonds.domain.model.RomIconFiltering
import me.magnum.melonds.domain.model.RomInfo
import me.magnum.melonds.domain.model.SaveStateSlot
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.domain.repositories.CheatsRepository
import me.magnum.melonds.domain.repositories.LayoutsRepository
import me.magnum.melonds.domain.repositories.RetroAchievementsRepository
import me.magnum.melonds.domain.repositories.RomsRepository
import me.magnum.melonds.domain.repositories.SaveStatesRepository
import me.magnum.melonds.domain.repositories.SettingsRepository
import me.magnum.melonds.impl.RomIconProvider
import me.magnum.melonds.packs.PackStore
import me.magnum.melonds.profiles.ProfileStore
import java.util.UUID
import javax.inject.Inject

/** What is stored about a game. Its menu needs that whether the game is running or not. */
class GameData @Inject constructor(
    val profiles: ProfileStore,
    val packs: PackStore,
    val roms: RomsRepository,
    private val icons: RomIconProvider,
    private val states: SaveStatesRepository,
    private val cheats: CheatsRepository,
    private val processors: RomFileProcessorFactory,
    private val settings: SettingsRepository,
    private val achievements: RetroAchievementsRepository,
    private val layouts: LayoutsRepository,
    private val permissions: UriPermissionManager,
) {
    suspend fun icon(rom: Rom): Bitmap? = icons.getRomIcon(rom)

    val smoothIcons get() = settings.getRomIconFiltering() == RomIconFiltering.LINEAR

    /** Empty if the folder of the states cannot be opened. Otherwise it has all slots, also those without a state. */
    suspend fun states(rom: Rom): List<SaveStateSlot> = withContext(Dispatchers.IO) { states.getRomSaveStates(rom) }

    suspend fun deleteState(rom: Rom, slot: SaveStateSlot) = withContext(Dispatchers.IO) { states.deleteRomSaveState(rom, slot) }

    suspend fun info(rom: Rom): RomInfo? = withContext(Dispatchers.IO) {
        processors.getFileRomProcessorForDocument(rom.uri)?.getRomInfo(rom)
    }

    suspend fun cheats(rom: Rom): List<CheatFolder> {
        val game = info(rom)?.let { cheats.findGameForRom(it) } ?: return emptyList()
        return cheats.getAllGameCheats(game).first()
    }

    suspend fun switchCheat(cheat: Cheat, enabled: Boolean) = cheats.updateCheatsStatus(listOf(cheat.copy(enabled = enabled)))

    /** Whether the next game starts in hardcore mode, which allows neither states nor cheats. */
    suspend fun isHardcore() = settings.isRetroAchievementsHardcoreEnabled() && achievements.isUserAuthenticated()

    /** The console of a game that has no choice of its own. */
    val defaultConsole get() = settings.getDefaultConsoleType()

    /** Null is the layout for all games. */
    suspend fun layoutName(id: UUID?): String =
        id?.let { layouts.getLayout(it)?.name } ?: layouts.getGlobalLayoutPlaceholder().name.orEmpty()

    /** Lets the app open a [file] of the user again after a restart. Not every storage app offers that. */
    fun keep(file: Uri, permission: Permission) {
        runCatching { permissions.persistFilePermissions(file, permission) }
    }
}
