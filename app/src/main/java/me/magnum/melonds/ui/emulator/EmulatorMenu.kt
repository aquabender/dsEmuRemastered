package me.magnum.melonds.ui.emulator

import android.graphics.Bitmap
import android.graphics.Color
import android.net.Uri
import android.view.Gravity
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.LinearLayout
import androidx.activity.result.ActivityResultCaller
import androidx.activity.result.contract.ActivityResultContracts
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.launch
import me.magnum.melonds.MelonEmulator
import me.magnum.melonds.R
import me.magnum.melonds.domain.model.SaveStateSlot
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.impl.system.CrashReport
import me.magnum.melonds.packs.GameTexture
import me.magnum.melonds.packs.PackExport
import me.magnum.melonds.packs.PackPainter
import me.magnum.melonds.packs.SeenTextures
import me.magnum.melonds.profiles.CartInfo
import me.magnum.melonds.profiles.Field
import me.magnum.melonds.ui.emulator.model.EmulatorState
import me.magnum.melonds.ui.emulator.model.LaunchArgs
import me.magnum.melonds.ui.menu.GameCard
import me.magnum.melonds.ui.menu.GameMenu
import me.magnum.melonds.ui.menu.Glass
import me.magnum.melonds.ui.menu.MenuHeader
import me.magnum.melonds.ui.menu.MenuPage
import me.magnum.melonds.ui.menu.MenuResults
import me.magnum.melonds.ui.menu.PageBuilder
import me.magnum.melonds.ui.menu.Pins
import me.magnum.melonds.ui.menu.Press
import me.magnum.melonds.ui.menu.ScreenPicture
import me.magnum.melonds.ui.menu.Stop
import me.magnum.melonds.ui.menu.TabbedMenu
import me.magnum.melonds.ui.menu.age
import me.magnum.melonds.ui.menu.largeButton
import me.magnum.melonds.ui.menu.stateCard
import me.magnum.melonds.ui.menu.title

internal class EmulatorResults(caller: ActivityResultCaller, tell: (EmulatorMenu.() -> Unit) -> Unit) : MenuResults<EmulatorMenu>(caller, tell) {
    val textures = caller.registerForActivityResult(ActivityResultContracts.CreateDocument("application/zip")) { uri ->
        if (uri != null) tell { exportTextures(uri) }
    }
}

/** The menu of a running game, or of the DS's own menu. Every change counts at once. */
internal class EmulatorMenu(private val activity: EmulatorActivity) : GameMenu(activity, activity.gameData, activity.menuResults) {
    private class Entry(val rom: Rom, val icon: Bitmap?, val cart: CartInfo?)

    private val model = activity.viewModel
    override val rom = (model.emulatorState.value as? EmulatorState.RunningRom)?.rom
    private val title = rom?.title ?: "DS system menu"
    private var icon = rom?.let(activity.gameData::knownIcon)
    private var recent = emptyList<Entry>()
    /** What the game shows while the menu is open. */
    private var scene: Bitmap? = null
    private val textures = TexturePage(scope, { menu.refresh() }) {
        activity.menuResults.textures.launch("${title.filter { it.isLetterOrDigit() || it in " -" }.trim()} textures.zip")
    }

    private val pages = listOfNotNull(
        MenuPage("Games", R.drawable.menu_games) { games() },
        rom?.let { MenuPage("States", R.drawable.menu_states) { states() } },
        MenuPage("Display", R.drawable.menu_display, canPin = true) { display() },
        rom?.let { MenuPage("Graphics", R.drawable.menu_graphics, canPin = true) { graphics() } },
        MenuPage("Sound", R.drawable.menu_sound, canPin = true) { sound() },
        MenuPage("Controls", R.drawable.menu_controls, ::moveStick, canPin = true) { controls() },
        rom?.let { MenuPage("Cheats", R.drawable.menu_cheats) { cheats() } },
        rom?.let { MenuPage("Packs", R.drawable.menu_packs) { packs() } },
        rom?.let { MenuPage("Textures", R.drawable.menu_textures) { textures() } },
        MenuPage("System", R.drawable.menu_system, canPin = true) {
            MelonEmulator.takeShaderProblem()?.let { CrashReport.problem("The graphics chip cannot draw a part of the picture", it) }
            system("press Reset in the Games tab")
        },
    )
    override val menu = TabbedMenu(activity, pages, ::header, "L1  R1   Change tab       A   Choose       B   Resume",
        pins = Pins(activity), shrinkPicture = activity::shrinkPicture) {
        activity.closeMenu(model::resumeEmulator)
    }

    init {
        scope.launch {
            scene = activity.takeScene()
            menu.glass = scene?.let { Glass.of(it) }
        }
        scope.launch {
            if (icon == null) {
                icon = rom?.let { data.icon(it) }
                if (icon != null) activity.mountMenu()
            }
            recent = data.roms.getRoms().first()
                .filter { it.lastPlayed != null && it.uri != rom?.uri }
                .sortedByDescending { it.lastPlayed }.take(8)
                .map { Entry(it, data.icon(it), data.profiles.cart(activity, it)) }
            if (recent.isNotEmpty()) menu.refresh()
        }
    }

    override val game get() = activity.game
    override val letters get() = MelonEmulator.getKnownLetters().takeIf { it >= 0 }
    override val two get() = activity.hasPeer
    override val canLoadStates get() = model.canLoadStates
    override val canCheat get() = model.canCheat
    override fun applySettings() = activity.applySettings()
    override fun applyPanels() = activity.updateDisplays(force = true)
    override fun applyControls() = activity.applyControls()
    override fun applyGraphics() = activity.applyGraphics()
    override fun applyProfile() = activity.applyProfile()
    override fun applyCheats() = model.onCheatsChanged()
    override fun applyLook() = activity.mountMenu()
    override fun widescreenStatus() = activity.widescreenStatus()
    override suspend fun takeTouchPicture() = model.takeTouchPicture()

    private fun header() = game?.cart.let { cart ->
        MenuHeader(title, listOf(rom?.developerName) + cart?.badges.orEmpty() + cart?.id, icon)
    }

    /** What is needed most, without a way through the tabs. */
    private fun PageBuilder.games() {
        quick()
        buttons(*listOfNotNull(
            Press("Reset", question = "Reset now?") { activity.closeMenu(model::resetEmulator) },
            Press("Stop", question = "Stop the game?") { activity.closeMenu { model.exitEmulator() } },
            if (model.hasAchievements) Press("Achievements") { activity.closeMenu(model::openAchievements) } else null,
        ).toTypedArray())
        section("Pinned. X on a setting, or a finger that stays on it, pins it here or takes it away")
        pages.forEach(::pinned)
        others()
    }

    private fun PageBuilder.quick() {
        val tiles = mutableListOf(ui.largeButton("Resume", "Go on playing", R.drawable.menu_play, primary = true) {
            activity.closeMenu(model::resumeEmulator)
        })
        if (rom != null) {
            if (slots == null) loadSlots()
            val state = slots?.find { it.slot == SaveStateSlot.QUICK_SAVE_SLOT && it.exists }
            tiles += ui.largeButton("Quick save", quickNote, R.drawable.menu_save) {
                save(state ?: SaveStateSlot(SaveStateSlot.QUICK_SAVE_SLOT, false, null, null)) { saved ->
                    quickNote = if (saved) "Saved" else "Not saved"
                }
            }
            val age = when {
                !canLoadStates -> "Not in hardcore mode"
                state != null -> state.lastUsedDate?.let { age(it) }.orEmpty()
                else -> if (slots == null) "" else "Nothing saved yet"
            }
            tiles += ui.largeButton("Quick load", age, R.drawable.menu_load, state?.takeIf { it.screenshot != null }?.let { statePicture(it, 8) },
                on = canLoadStates && (state != null || slots == null)) {
                scope.launch {
                    if (slots == null) loadSlots().join()
                    slots?.find { it.slot == SaveStateSlot.QUICK_SAVE_SLOT && it.exists }?.let(::load)
                }
            }
        }
        val line = ui.row()
        for (tile in tiles) line.addView(tile, LinearLayout.LayoutParams(0, -1, 1f).apply { setMargins(ui.dp(4), ui.dp(4), ui.dp(4), ui.dp(4)) })
        // The pad can go to all of them, also to one that does nothing now. Otherwise somebody who is quick would save instead of load.
        add(line, tiles.map { tile -> Stop(tile) { if (tile.isEnabled) tile.performClick() } }, gap = 0)
    }

    private fun PageBuilder.others() {
        if (recent.isEmpty()) return
        section("Other games")
        val columns = maxOf(2, minOf(5, (width - 52) / 180))
        val size = minOf(190, (width - 60) / columns - 10)
        for (group in recent.chunked(columns)) {
            val cards = group.map { entry ->
                card(entry.icon, entry.rom.title, entry.cart, entry.rom.developerName,
                    Press("Play", R.drawable.menu_play, primary = true, question = "Stop and play?") { play(entry.rom) })
            }
            val line = ui.row().apply { gravity = Gravity.CENTER_HORIZONTAL }
            for (view in cards) line.addView(view, LinearLayout.LayoutParams(ui.dp(size), -1).apply {
                setMargins(ui.dp(5), 0, ui.dp(5), 0)
            })
            add(line, cards.map(::stop))
        }
    }

    private fun PageBuilder.card(icon: Bitmap?, name: String, cart: CartInfo?, maker: String, press: Press) =
        GameCard(ui, button(press), ui.ring(18)).apply {
            show(icon, data.smoothIcons)
            title(name)
            facts(maker, cart)
            setOnClickListener { button.performClick() }
        }

    private fun play(rom: Rom) = activity.closeMenu {
        activity.intent = EmulatorActivity.getRomEmulatorActivityIntent(activity, rom)
        model.relaunchWithNewArgs(LaunchArgs.RomObject(rom))
    }

    private fun PageBuilder.states() {
        val slots = slotsOrNote() ?: return
        if (!canLoadStates) text("Hardcore mode only allows saving.")
        else if (settings.getBoolean("enable_rewind", false)) {
            action("Rewind", "Pick a moment from the last ${rewindSeconds()} seconds",
                Press("Open") { activity.closeMenu(model::onOpenRewind) })
        }
        // A new state is always made at the same place, and shows up beside it then.
        val free = slots.firstOrNull { !it.exists && it.canHaveName }
        if (free == null) text("All eight places have a state. Save over one of them, or delete one.")
        stateCards(slots.filter { it.exists }, free?.let { newState(it) }) { slot ->
            listOfNotNull(
                if (canLoadStates) Press("Load", primary = true) { load(slot) } else null,
                if (slot.slot != SaveStateSlot.LEFT_OFF_SLOT) Press("Save", question = "Replace this state?") { save(slot) } else null,
                naming(slot),
                deletion(slot),
            )
        }
    }

    /** It shows what the state will show. */
    private fun PageBuilder.newState(slot: SaveStateSlot) = stateCard("new", ScreenPicture(ui).apply {
        image.setImageBitmap(scene)
        image.alpha = .4f
        addView(ImageView(context).apply {
            setImageDrawable(ui.icon(R.drawable.menu_add, 44, Color.WHITE))
            scaleType = ImageView.ScaleType.CENTER
        }, FrameLayout.LayoutParams(-1, -1))
    }, "New state", describe(slot), listOf(Press("Save", primary = true) { save(slot) }))

    private var quickNote = "Keep this place"
    private var saving = false

    /** The menu stays open, with the new state in it. */
    private fun save(slot: SaveStateSlot, done: (Boolean) -> Unit = {}) {
        // A second press must not make a second state.
        if (saving) return
        saving = true
        scope.launch {
            try {
                done(model.saveStateToSlot(slot))
            } finally {
                saving = false
            }
            forgetPicture(slot)
            loadSlots()
        }
    }

    private fun load(slot: SaveStateSlot) = activity.closeMenu { model.loadStateFromSlot(slot) }

    private fun PageBuilder.display() {
        screens(activity.screensSwapped) { if (activity.screensSwapped != it) activity.swapScreen() }
        if (rom != null) widescreen()
        wholePixels()
        if (!activity.canUseTwoPanels) return
        // Nobody may have said yet which panel is the upper one, or that panel is gone.
        panelChoice { if (!two) activity.closeMenu(activity::identifyPanels) }
        if (two) action("Same size on both panels", "Line up the pictures by hand, across the hinge",
            Press("Adjust") { activity.closeMenu(activity::startCalibration) })
        action("Which panel is which", "If the upper and the lower picture are mixed up",
            Press("Assign") { activity.closeMenu(activity::identifyPanels) })
    }

    private fun PageBuilder.graphics() {
        val profile = profileOrNote() ?: return
        choice("Picture", "Original is the plain DS picture, to compare. It is never saved", listOf("Original", "Enhanced"),
            if (model.showingOriginal) 0 else 1) { activity.applyGraphics(original = it == 0) }
        drawing(profile)
        info("Speed", activity.graphicsSummary())
    }

    private fun PageBuilder.textures() {
        if (!canScale) return text("The list of textures needs OpenGL ES 3.1.")
        val style = largeStyle() ?: return text(describeMissingGame())
        val collects = model.runtimeRendererConfiguration.value?.usesGl != false
        textures.show(this, style, if (collects) null
            else "New textures only come in while the graphics chip draws the 3D scene. For that, choose Enhanced and a 3D resolution under Graphics.")
    }

    /** The style of the game's own profile, or the one that is clearer. */
    private fun largeStyle() = profile()?.let { if (it[Field.textures] == GameTexture.SMOOTH) GameTexture.SMOOTH else GameTexture.SHARP }

    fun exportTextures(uri: Uri) {
        val export = PackExport(profile()?.game ?: return, title, draw = PackPainter(largeStyle() ?: return)::draw)
        val textures = SeenTextures.all().textures
        PackExport.start(activity, uri, textures.size) { file, progress -> export.write(textures, file, progress) }
    }
}
