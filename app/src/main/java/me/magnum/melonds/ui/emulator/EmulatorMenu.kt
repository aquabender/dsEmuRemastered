package me.magnum.melonds.ui.emulator

import android.graphics.Bitmap
import android.net.Uri
import android.view.Gravity
import android.view.View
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
import me.magnum.melonds.ui.menu.MenuHeader
import me.magnum.melonds.ui.menu.MenuPage
import me.magnum.melonds.ui.menu.MenuResults
import me.magnum.melonds.ui.menu.PageBuilder
import me.magnum.melonds.ui.menu.Press
import me.magnum.melonds.ui.menu.TabbedMenu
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
    private val textures = TexturePage(scope, { menu.refresh() }) {
        activity.menuResults.textures.launch("${title.filter { it.isLetterOrDigit() || it in " -" }.trim()} textures.zip")
    }

    private val pages = listOfNotNull(
        MenuPage("Games", R.drawable.menu_games) { games() },
        rom?.let { MenuPage("States", R.drawable.menu_states) { states() } },
        MenuPage("Display", R.drawable.menu_display) { display() },
        rom?.let { MenuPage("Graphics", R.drawable.menu_graphics) { graphics() } },
        MenuPage("Sound", R.drawable.menu_sound) { sound() },
        MenuPage("Controls", R.drawable.menu_controls, ::moveStick) { controls() },
        rom?.let { MenuPage("Cheats", R.drawable.menu_cheats) { cheats() } },
        rom?.let { MenuPage("Packs", R.drawable.menu_packs) { packs() } },
        rom?.let { MenuPage("Textures", R.drawable.menu_textures) { textures() } },
        MenuPage("System", R.drawable.menu_system) {
            MelonEmulator.takeShaderProblem()?.let { CrashReport.problem("The graphics chip cannot draw a part of the picture", it) }
            system("press Reset in the Games tab")
        },
    )
    override val menu = TabbedMenu(activity, pages, ::header, "L1  R1   Change tab       A   Choose       B   Resume",
        shrinkPicture = activity::shrinkPicture) {
        activity.closeMenu(model::resumeEmulator)
    }

    init {
        scope.launch { menu.picture = activity.takeScene() }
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

    private fun PageBuilder.games() {
        val columns = maxOf(2, minOf(5, (width - 52) / 180))
        val cards = mutableListOf(card(icon, title, game?.cart, rom?.developerName.orEmpty(), true,
            Press("Resume", R.drawable.menu_play, primary = true) { activity.closeMenu(model::resumeEmulator) }))
        recent.mapTo(cards) { entry ->
            card(entry.icon, entry.rom.title, entry.cart, entry.rom.developerName, false,
                Press("Play", R.drawable.menu_play, primary = true, question = "Stop and play?") { play(entry.rom) })
        }
        val size = minOf(190, (width - 60) / columns - 10)
        fun show(views: List<View>) = views.chunked(columns).forEach { group ->
            val line = ui.row().apply { gravity = Gravity.CENTER_HORIZONTAL }
            for (view in group) line.addView(view, LinearLayout.LayoutParams(ui.dp(size), -1).apply {
                setMargins(ui.dp(5), 0, ui.dp(5), 0)
            })
            add(line, group.map(::stop))
        }
        // Beside the game, the cards need more rows. What is for the running game stays near its card then.
        val first = if (menu.beside) 1 else cards.size
        show(cards.take(first))
        buttons(*listOfNotNull(
            Press("Reset", question = "Reset now?") { activity.closeMenu(model::resetEmulator) },
            Press("Stop", question = "Stop the game?") { activity.closeMenu { model.exitEmulator() } },
            if (model.hasAchievements) Press("Achievements") { activity.closeMenu(model::openAchievements) } else null,
        ).toTypedArray())
        show(cards.drop(first))
    }

    private fun PageBuilder.card(icon: Bitmap?, name: String, cart: CartInfo?, maker: String, running: Boolean, press: Press) =
        GameCard(ui, button(press), ui.ring(14)).apply {
            show(icon, data.smoothIcons)
            title(name)
            facts(maker, cart, if (running) "Running" else null)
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
        // The place where the game was left comes last, if there is one.
        stateCards(slots.filter { it.exists || it.slot != SaveStateSlot.LEFT_OFF_SLOT }) { slot ->
            listOfNotNull(
                if (slot.exists && canLoadStates) Press("Load", primary = true) {
                    activity.closeMenu { model.loadStateFromSlot(slot) }
                } else null,
                if (slot.slot != SaveStateSlot.LEFT_OFF_SLOT) Press("Save", question = if (slot.exists) "Replace this state?" else null) {
                    scope.launch {
                        model.saveStateToSlot(slot)
                        forgetPicture(slot)
                        loadSlots()
                    }
                } else null,
                if (slot.exists) deletion(slot) else null,
            )
        }
    }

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
