package me.magnum.melonds.ui.romlist

import android.app.Activity
import android.content.Intent
import android.graphics.Bitmap
import android.net.Uri
import android.view.Gravity
import android.view.WindowManager
import android.widget.FrameLayout
import androidx.activity.ComponentActivity
import androidx.activity.result.ActivityResultCaller
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AlertDialog
import androidx.documentfile.provider.DocumentFile
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.joinAll
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import me.magnum.melonds.R
import me.magnum.melonds.common.Permission
import me.magnum.melonds.common.contracts.FilePickerContract
import me.magnum.melonds.databinding.DialogTextInputBinding
import me.magnum.melonds.domain.model.ConsoleType
import me.magnum.melonds.domain.model.SaveStateSlot
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.domain.model.rom.config.RomConfig
import me.magnum.melonds.domain.model.rom.config.RomGbaSlotConfig
import me.magnum.melonds.domain.model.rom.config.RuntimeConsoleType
import me.magnum.melonds.domain.model.rom.config.RuntimeMicSource
import me.magnum.melonds.parcelables.RomParcelable
import me.magnum.melonds.profiles.Field
import me.magnum.melonds.profiles.GameIdentity
import me.magnum.melonds.ui.emulator.EmulatorActivity
import me.magnum.melonds.ui.layouts.LayoutSelectorActivity
import me.magnum.melonds.ui.menu.GameData
import me.magnum.melonds.ui.menu.GameIcon
import me.magnum.melonds.ui.menu.GameMenu
import me.magnum.melonds.ui.menu.MenuHeader
import me.magnum.melonds.ui.menu.MenuPage
import me.magnum.melonds.ui.menu.MenuResults
import me.magnum.melonds.ui.menu.PageBuilder
import me.magnum.melonds.ui.menu.Press
import me.magnum.melonds.ui.menu.TabbedMenu
import me.magnum.melonds.ui.menu.title
import me.magnum.melonds.ui.romdetails.RomDetailsActivity
import java.util.UUID

/** The screens that only a game in the library opens. */
internal class LibraryResults(caller: ActivityResultCaller, tell: (LibraryMenu.() -> Unit) -> Unit) : MenuResults<LibraryMenu>(caller, tell) {
    val layout = caller.registerForActivityResult(ActivityResultContracts.StartActivityForResult()) { result ->
        if (result.resultCode == Activity.RESULT_OK) {
            val id = result.data?.getStringExtra(LayoutSelectorActivity.KEY_SELECTED_LAYOUT_ID)?.let(UUID::fromString)
            tell { useLayout(id) }
        }
    }
    val gbaGame = caller.registerForActivityResult(FilePickerContract(Permission.READ)) { uri ->
        if (uri != null) tell { useGbaGame(uri) }
    }
    val gbaSave = caller.registerForActivityResult(FilePickerContract(Permission.READ_WRITE)) { uri ->
        if (uri != null) tell { useGbaSave(uri) }
    }
}

/** The menu of a game in the library. The game is not running, so a choice counts from its next start. */
internal class LibraryMenu(
    private val library: LibraryPanels,
    private val host: ComponentActivity,
    data: GameData,
    private val results: LibraryResults,
    rom: Rom,
    tab: Int,
    /** Whether it lies over the library. Otherwise it is on the lower panel. */
    val covers: Boolean,
) : GameMenu(host, data, results) {
    public override var rom = rom
        private set
    override var game: GameIdentity? = null
        private set
    override val letters get() = game?.let { data.profiles.letters(host, it.key) }
    override val two get() = library.two
    private var icon: Bitmap? = null
    private var cart = data.profiles.knownCart(rom)
    private var hardcore = false

    private val pages = listOf(
        MenuPage("Game", R.drawable.menu_games) { start() },
        MenuPage("States", R.drawable.menu_states) { states() },
        MenuPage("Display", R.drawable.menu_display) { display() },
        MenuPage("Graphics", R.drawable.menu_graphics) { profileOrNote()?.let { drawing(it) } },
        MenuPage("Sound", R.drawable.menu_sound) { sound() },
        MenuPage("Controls", R.drawable.menu_controls, ::moveStick) { controls() },
        MenuPage("Cheats", R.drawable.menu_cheats) { cheats() },
        MenuPage("Packs", R.drawable.menu_packs) { packs() },
        MenuPage("System", R.drawable.menu_system) {
            system("use the Game tab")
            version()
        },
    )
    override val menu = TabbedMenu(host, pages, ::header, INSIDE, tab, covers) { library.leave() }
    val tab get() = menu.chosen

    /** Whether the pad is in the tabs. It always is as long as they lie over the library. */
    var entered = true
        set(value) {
            field = value
            menu.entered = value
            menu.hint = if (value) INSIDE else OUTSIDE
        }

    private val about = scope.launch {
        icon = data.icon(rom)
        cart = cart ?: data.profiles.cart(host, rom)
        menu.rebuild()
    }
    private val state = scope.launch {
        hardcore = data.isHardcore()
        loadSlots().join()
    }

    /** Waits for what the first page and the bar at the top show. */
    suspend fun load() = joinAll(about, state)

    override fun reload() {
        super.reload()
        scope.launch {
            hardcore = data.isHardcore()
            menu.refresh()
        }
        // This only reads the file again if it is another one now.
        if (reading != null) identify()
    }

    /** The library has news about the game. */
    fun update(rom: Rom) {
        val old = this.rom
        this.rom = rom
        if (old.title != rom.title) menu.rebuild() else if (old != rom) menu.refresh()
    }

    // The settings of a game belong to the hash of its file. A quick look at many games does not read all of them.

    private var reading: Job? = null

    /** The user is about to use the tabs. A packed game still waits until one of them needs it, because it takes longer. */
    fun prepare() {
        if (reading == null && rom.fileName.endsWith(".nds", ignoreCase = true)) identify()
    }

    override val findingGame get() = game == null && reading?.isCompleted != true

    private fun identify() = scope.launch {
        game = try {
            data.profiles.identify(host, rom)
        } catch (cancel: CancellationException) {
            throw cancel
        } catch (_: Exception) {
            null
        }
        menu.refresh()
    }.also { reading = it }

    override fun describeMissingGame(): String {
        if (reading == null) identify()
        return if (reading?.isCompleted == true) "The file of this game cannot be read." else super.describeMissingGame()
    }

    override suspend fun findGame(): GameIdentity? {
        (reading ?: identify()).join()
        return game
    }

    private val console get() = rom.config.runtimeConsoleType.targetConsoleType ?: data.defaultConsole

    /** Why the game cannot start from a state, or null if it can. */
    private val obstacle get() = when {
        hardcore -> "Hardcore mode always starts from the beginning"
        console == ConsoleType.DSi -> "In DSi mode a game always starts from the beginning"
        else -> null
    }

    override val canLoadStates get() = !hardcore
    override val canCheat get() = !hardcore
    override fun applyPanels() = library.panelsChanged()
    override fun applyLook() = host.recreate()

    /** The touch screen in the newest picture of the game. */
    override suspend fun takeTouchPicture(): Bitmap? {
        val newest = data.states(rom).filter { it.screenshot != null }.maxByOrNull { it.lastUsedDate?.time ?: 0 } ?: return null
        return picture(newest)?.let { Bitmap.createBitmap(it, 0, it.height / 2, it.width, it.height / 2) }
    }

    private fun header() = cart.let { cart ->
        MenuHeader(rom.title, rom.developerName, cart?.badges.orEmpty(), cart?.id.orEmpty(), icon)
    }

    // Game

    private fun change(config: RomConfig) {
        val old = rom
        rom = rom.copy(config = config)
        data.roms.updateRomConfig(rom, config)
        if (old.title != rom.title) menu.rebuild() else menu.refresh()
    }

    private fun PageBuilder.start() {
        play()
        action("Name", rom.title, Press("Rename") { rename() })
        if (rom.isDsiWareTitle) info("Console", "DSi. This game does not run on a DS")
        else choice("Console", "Auto is the ${if (data.defaultConsole == ConsoleType.DSi) "DSi" else "DS"}, as in the settings for all games",
            listOf("Auto", "DS", "DSi"), rom.config.runtimeConsoleType.ordinal) {
            change(rom.config.copy(runtimeConsoleType = RuntimeConsoleType.entries[it]))
        }
        gbaSlot()
        choice("Microphone", "For this game. Auto is what the Sound tab says", listOf("Auto", "Off", "Blow", "Device"),
            rom.config.runtimeMicSource.ordinal) {
            change(rom.config.copy(runtimeMicSource = RuntimeMicSource.entries[it]))
        }
        // The panels have places of their own for the screens.
        if (!panels.enabled) action("Layout", layoutName(), Press("Choose") {
            results.layout.launch(Intent(host, LayoutSelectorActivity::class.java)
                .putExtra(LayoutSelectorActivity.KEY_SELECTED_LAYOUT_ID, rom.config.layoutId?.toString()))
        })
        action("Achievements", "The list of this game at RetroAchievements", Press("Open") {
            host.startActivity(Intent(host, RomDetailsActivity::class.java).putExtra(RomDetailsActivity.KEY_ROM, RomParcelable(rom)))
        })
        info("Last played", rom.totalPlayTime.toComponents { hours, minutes, _, _ ->
            val time = if (hours > 0) "$hours h $minutes min in all" else if (minutes > 0) "$minutes min in all" else null
            listOfNotNull(describe(rom.lastPlayed) ?: "Never", time).joinToString("  ·  ")
        })
        info("File", rom.fileName)
    }

    /** The button to play is there at once. What is not known yet does not move it later. */
    private fun PageBuilder.play() {
        val goesOn = obstacle == null && settings.getBoolean("continue_where_left_off", true)
        val place = slots?.find { it.slot == SaveStateSlot.LEFT_OFF_SLOT && it.exists }?.takeIf { goesOn }
        val picture = if (place != null) statePicture(place) else FrameLayout(ui.context).apply {
            addView(GameIcon(ui, 60).apply { show(icon) }, FrameLayout.LayoutParams(ui.dp(60), ui.dp(60), Gravity.CENTER))
        }
        val play = Press("Play", R.drawable.menu_play, primary = true) { library.playFromTabs(rom) }
        val (view, stops) = if (place != null) {
            stateCard(picture, "Where you left off", describe(place.lastUsedDate) ?: "", listOf(play,
                Press("Start over", question = "Give up this place and start over?") { library.playFromTabs(rom, EmulatorActivity.START_OVER) }))
        } else {
            val reason = obstacle ?: when {
                !goesOn -> "Continuing is off, see the System tab"
                slots == null -> "Looking for the place where you left off…"
                else -> "You have not left this game anywhere yet"
            }
            stateCard(picture, "From the beginning", reason, listOf(play))
        }
        add(view, stops, gap = 0)
    }

    private fun rename() {
        // The lower panel does not lie under a question that is open on the upper one.
        if (!host.hasWindowFocus()) return
        val field = DialogTextInputBinding.inflate(host.layoutInflater)
        field.editText.setText(rom.title)
        field.editText.selectAll()
        fun use(name: String?) = change(rom.config.copy(customName = name?.takeIf { it.isNotEmpty() && it != rom.name }))
        AlertDialog.Builder(host)
            .setTitle(R.string.name_of_game)
            .setView(field.root)
            .setPositiveButton(R.string.ok) { _, _ -> use(field.editText.text.toString().trim()) }
            .setNegativeButton(R.string.cancel, null)
            .apply { if (rom.config.customName != null) setNeutralButton(R.string.original_name) { _, _ -> use(null) } }
            .create().apply {
                window?.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_VISIBLE)
                show()
            }
        field.editText.requestFocus()
    }

    /** Comes back if the slot is a game again. */
    private var gba = rom.config.gbaSlotConfig as? RomGbaSlotConfig.GbaRom ?: RomGbaSlotConfig.GbaRom(null, null)

    private fun PageBuilder.gbaSlot() {
        val contents = listOf(RomGbaSlotConfig.None, gba, RomGbaSlotConfig.RumblePak, RomGbaSlotConfig.MemoryExpansion)
        val current = rom.config.gbaSlotConfig
        choice("GBA slot", "What is in the lower slot of the DS", listOf("Empty", "GBA game", "Rumble", "Memory"),
            contents.indexOfFirst { it::class == current::class }) { change(rom.config.copy(gbaSlotConfig = contents[it])) }
        if (current !is RomGbaSlotConfig.GbaRom) return
        action("GBA game", nameOf(current.romPath), Press("Choose") { results.gbaGame.launch(null to null) })
        action("GBA save file", nameOf(current.savePath), Press("Choose") { results.gbaSave.launch(null to null) })
    }

    fun useGbaGame(file: Uri) {
        data.keep(file, Permission.READ)
        use(gba.copy(romPath = file))
    }

    fun useGbaSave(file: Uri) {
        data.keep(file, Permission.READ_WRITE)
        use(gba.copy(savePath = file))
    }

    private fun use(slot: RomGbaSlotConfig.GbaRom) {
        gba = slot
        change(rom.config.copy(gbaSlotConfig = slot))
    }

    private val names = mutableMapOf<Any?, String>()

    /** A name that takes a moment to [find]. The page shows it as soon as it is there. */
    private fun known(key: Any?, find: suspend () -> String) = names.getOrPut(key) {
        scope.launch {
            names[key] = find()
            menu.refresh()
        }
        "…"
    }

    private fun nameOf(file: Uri?) = if (file == null) "Not chosen" else known(file) {
        withContext(Dispatchers.IO) { runCatching { DocumentFile.fromSingleUri(host, file)?.name }.getOrNull() } ?: "This file is missing"
    }

    private fun layoutName() = known(rom.config.layoutId) { data.layoutName(rom.config.layoutId) }

    fun useLayout(id: UUID?) = change(rom.config.copy(layoutId = id))

    // The other tabs

    private fun PageBuilder.states() {
        val slots = slotsOrNote() ?: return
        obstacle?.let { text("$it.") }
        val saved = slots.filter { it.exists }
        if (saved.isEmpty()) return text("There are no states of this game yet. Its menu saves them while it runs.")
        stateCards(saved) { slot ->
            listOfNotNull(if (obstacle == null) Press("Play from here", primary = true) { library.playFromTabs(rom, slot.slot) } else null, deletion(slot))
        }
    }

    private fun PageBuilder.display() {
        profileOrNote()?.let { profile ->
            screens(profile[firstScreen] == 1) {}
            widescreen()
        }
        if (findingGame) return
        wholePixels()
        if (library.canUseTwoPanels) panelChoice()
    }

    private fun PageBuilder.version() {
        val game = game ?: return
        info("Version of the game", listOfNotNull(game.version, "SHA-256 ${game.key.sha256.take(16)}…").joinToString("  ·  "))
    }

    private companion object {
        const val INSIDE = "L1  R1   Change tab       A   Choose       B   Back to the games"
        const val OUTSIDE = "A   Play       L1  R1   Use these tabs"
    }
}
