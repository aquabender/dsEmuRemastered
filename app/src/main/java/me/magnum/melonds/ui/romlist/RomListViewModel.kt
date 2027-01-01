package me.magnum.melonds.ui.romlist

import android.net.Uri
import androidx.lifecycle.SavedStateHandle
import androidx.lifecycle.ViewModel
import androidx.lifecycle.viewModelScope
import dagger.hilt.android.lifecycle.HiltViewModel
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.flow.launchIn
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import me.magnum.melonds.common.DirectoryAccessValidator
import me.magnum.melonds.common.Permission
import me.magnum.melonds.common.UriPermissionManager
import me.magnum.melonds.domain.model.SortingMode
import me.magnum.melonds.domain.model.SortingOrder
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.domain.repositories.RomsRepository
import me.magnum.melonds.domain.repositories.SettingsRepository
import me.magnum.melonds.impl.RomIconProvider
import me.magnum.melonds.ui.menu.title
import me.magnum.melonds.utils.EventSharedFlow
import me.magnum.melonds.utils.SubjectSharedFlow
import java.text.Normalizer
import javax.inject.Inject

/** What is left of a letter with an accent after its normalization, apart from the letter. */
private val ACCENTS = Regex("\\p{Mn}+")

@HiltViewModel
class RomListViewModel @Inject constructor(
    private val romsRepository: RomsRepository,
    private val settingsRepository: SettingsRepository,
    private val romIconProvider: RomIconProvider,
    private val uriPermissionManager: UriPermissionManager,
    private val directoryAccessValidator: DirectoryAccessValidator,
    private val savedState: SavedStateHandle,
) : ViewModel() {

    // Where the user is in the library. Android can end the app while another screen is open, and the file that was
    // picked there still has to reach the right game.

    var librarySelection: Uri?
        get() = savedState["library_game"]
        set(value) { savedState["library_game"] = value }

    var libraryTab: Int
        get() = savedState["library_tab"] ?: 0
        set(value) { savedState["library_tab"] = value }

    var libraryInside: Boolean
        get() = savedState["library_inside"] ?: false
        set(value) { savedState["library_inside"] = value }

    /** Whether the page for all games is open. */
    var libraryMore: Boolean
        get() = savedState["library_more"] ?: false
        set(value) { savedState["library_more"] = value }

    /** What the user looks for, as they have written it. Empty shows all games. */
    var librarySearch = ""
        set(value) {
            field = value
            _searchQuery.tryEmit(withoutAccents(value))
        }

    /** Where the game starts that the app is checking right now, see [me.magnum.melonds.ui.emulator.EmulatorActivity.KEY_START]. */
    var libraryStart: Int?
        get() = savedState["library_start"]
        set(value) { savedState["library_start"] = value }

    private val _searchQuery = MutableStateFlow("")
    private var sortingMode = settingsRepository.getRomSortingMode()
    private var sortingOrder = settingsRepository.getRomSortingOrder()

    private val _hasSearchDirectories = SubjectSharedFlow<Boolean>()
    val hasSearchDirectories: Flow<Boolean> = _hasSearchDirectories

    private val _invalidDirectoryAccessEvent = EventSharedFlow<Unit>()
    val invalidDirectoryAccessEvent: Flow<Unit> = _invalidDirectoryAccessEvent

    private val _roms = MutableStateFlow<List<Rom>?>(null)
    val roms = _roms.asStateFlow()

    val onRomIconFilteringChanged = settingsRepository.observeRomIconFiltering()

    val romScanningStatus = romsRepository.getRomScanningStatus()

    init {
        viewModelScope.launch {
            settingsRepository.observeRomSearchDirectories()
                .distinctUntilChanged()
                .collect { directories ->
                    _hasSearchDirectories.tryEmit(directories.isNotEmpty())
                }
        }

        combine(romsRepository.getRoms(), _searchQuery) { roms, query ->
            val romList = if (query.isEmpty()) {
                roms
            } else {
                withContext(Dispatchers.Default) {
                    roms.filter { rom ->
                        if (!isActive) {
                            return@withContext emptyList()
                        }

                        listOf(rom.title, rom.name, rom.fileName).any { withoutAccents(it).contains(query, true) }
                    }
                }
            }

            _roms.value = sorted(romList)
        }.launchIn(viewModelScope)
    }

    fun refreshRoms() {
        romsRepository.rescanRoms()
    }

    private fun withoutAccents(text: String) = Normalizer.normalize(text, Normalizer.Form.NFD).replace(ACCENTS, "")

    /** The order of the games. 0 and 1 are by name, 2 and 3 by the day they were played last. The odd ones are turned around. */
    var sorting: Int
        get() = 2 * sortingMode.ordinal + if (sortingOrder == sortingMode.defaultOrder) 0 else 1
        set(value) {
            sortingMode = SortingMode.entries[value / 2]
            sortingOrder = if (value % 2 == 0) sortingMode.defaultOrder else SortingOrder.entries.first { it != sortingMode.defaultOrder }
            settingsRepository.setRomSortingMode(sortingMode)
            settingsRepository.setRomSortingOrder(sortingOrder)
            _roms.value = _roms.value?.let(::sorted)
        }

    private fun sorted(roms: List<Rom>): List<Rom> {
        val byName = compareBy(String.CASE_INSENSITIVE_ORDER, Rom::title)
        val comparator = when (sortingMode) {
            SortingMode.ALPHABETICALLY -> byName
            SortingMode.RECENTLY_PLAYED -> compareBy { it.lastPlayed }
        }
        // The games that were never played stay together, in the order of their names.
        return roms.sortedWith((if (sortingOrder == SortingOrder.ASCENDING) comparator else comparator.reversed()).then(byName))
    }

    fun addRomSearchDirectory(directoryUri: Uri) {
        val accessValidationResult = directoryAccessValidator.getDirectoryAccessForPermission(directoryUri, Permission.READ_WRITE)

        if (accessValidationResult == DirectoryAccessValidator.DirectoryAccessResult.OK) {
            uriPermissionManager.persistDirectoryPermissions(directoryUri, Permission.READ_WRITE)
            settingsRepository.addRomSearchDirectory(directoryUri)
        } else {
            _invalidDirectoryAccessEvent.tryEmit(Unit)
        }
    }

    suspend fun getRomIcon(rom: Rom): RomIcon {
        val romIconBitmap = romIconProvider.getRomIcon(rom)
        val iconFiltering = settingsRepository.getRomIconFiltering()
        return RomIcon(romIconBitmap, iconFiltering)
    }
}