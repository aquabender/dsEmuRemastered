package me.magnum.melonds.ui.emulator

import android.content.Intent
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Color
import android.net.Uri
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.Space
import androidx.core.content.edit
import androidx.preference.PreferenceManager
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.MainScope
import kotlinx.coroutines.cancel
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.delay
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import me.magnum.melonds.R
import me.magnum.melonds.domain.model.CheatFolder
import me.magnum.melonds.domain.model.SaveStateSlot
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.packs.PackManifest
import me.magnum.melonds.packs.PackRef
import me.magnum.melonds.parcelables.RomInfoParcelable
import me.magnum.melonds.profiles.CartInfo
import me.magnum.melonds.profiles.Field
import me.magnum.melonds.profiles.GameProfile
import me.magnum.melonds.profiles.HorizonCamera
import me.magnum.melonds.profiles.StickPreview
import me.magnum.melonds.profiles.TwinUi
import me.magnum.melonds.profiles.Widescreen
import me.magnum.melonds.profiles.supportsScaled3D
import me.magnum.melonds.ui.cheats.CheatsActivity
import me.magnum.melonds.ui.emulator.model.EmulatorState
import me.magnum.melonds.ui.emulator.model.LaunchArgs
import me.magnum.melonds.ui.emulator.render.ExternalPresentation
import me.magnum.melonds.ui.menu.MenuHeader
import me.magnum.melonds.ui.menu.MenuPage
import me.magnum.melonds.ui.menu.PageBuilder
import me.magnum.melonds.ui.menu.Press
import me.magnum.melonds.ui.menu.Stop
import me.magnum.melonds.ui.menu.TabbedMenu
import me.magnum.melonds.ui.menu.TabbedMenu.Companion.picture
import me.magnum.melonds.ui.menu.Wrap
import me.magnum.melonds.ui.settings.SettingsActivity
import java.text.DateFormat
import kotlin.math.roundToInt

/** The menu of a running game, or of the DS's own menu: what is on its pages. Every change counts at once. */
internal class EmulatorMenu(private val activity: EmulatorActivity) {
    private class Entry(val rom: Rom, val icon: Bitmap?, val cart: CartInfo?)

    private val model = activity.viewModel
    private val settings = PreferenceManager.getDefaultSharedPreferences(activity)
    private val rom = (model.emulatorState.value as? EmulatorState.RunningRom)?.rom
    private val title = rom?.let { it.config.customName ?: it.name } ?: "DS system menu"
    private val canScale = activity.supportsScaled3D()
    private val scope = MainScope()

    private var icon: Bitmap? = null
    private var recent = emptyList<Entry>()
    private var slots: List<SaveStateSlot>? = null
    private val pictures = mutableMapOf<Int, Pair<SaveStateSlot, Bitmap>>()
    private var cheats: List<CheatFolder>? = null
    private var openFolder: Long? = null
    private var touchPicture: Bitmap? = null
    private var preview: StickPreview? = null
    private var packNews: String? = null
    private var importing = false

    private val pages = listOfNotNull(
        MenuPage("Games", R.drawable.menu_games) { games() },
        rom?.let { MenuPage("States", R.drawable.menu_states) { states() } },
        MenuPage("Display", R.drawable.menu_display) { display() },
        rom?.let { MenuPage("Graphics", R.drawable.menu_graphics) { graphics() } },
        MenuPage("Sound", R.drawable.menu_sound) { sound() },
        MenuPage("Controls", R.drawable.menu_controls, ::moveStick) { controls() },
        rom?.let { MenuPage("Cheats", R.drawable.menu_cheats) { cheats() } },
        rom?.let { MenuPage("Packs", R.drawable.menu_packs) { packs() } },
        MenuPage("System", R.drawable.menu_system) { system() },
    )
    private val menu = TabbedMenu(activity, pages, ::header, "L1  R1   Change tab       A   Choose       B   Resume") {
        activity.closeMenu(model::resumeEmulator)
    }

    init {
        scope.launch {
            icon = rom?.let { activity.romIcons.getRomIcon(it) }
            if (icon != null) activity.mountMenu()
            recent = activity.roms.getRoms().first()
                .filter { it.lastPlayed != null && it.uri != rom?.uri }
                .sortedByDescending { it.lastPlayed }.take(8)
                .map { Entry(it, activity.romIcons.getRomIcon(it), activity.profiles.cart(activity, it)) }
            if (recent.isNotEmpty()) menu.refresh()
        }
    }

    fun mount(lower: ExternalPresentation?) = menu.mount(lower)
    fun refresh() = menu.refresh()
    fun onKey(code: Int, repeated: Boolean) = menu.onKey(code, repeated)
    fun onMotion(event: MotionEvent) = menu.onMotion(event)

    fun close() {
        if (late?.isActive == true) activity.applySettings()
        scope.cancel()
        menu.close()
    }

    private fun header() = activity.game?.cart.let { cart ->
        MenuHeader(title, rom?.developerName.orEmpty(), cart?.badges.orEmpty(),
            // Homemade games often have no maker code.
            cart?.let { "Game ID ${it.code}" + if ('#' in it.maker) "" else "   Maker ${it.maker}" }.orEmpty(), icon)
    }

    // The game's profile. Without the identity of its file nothing can be stored for it yet.

    private fun profile(): GameProfile? = activity.game?.key?.let { key ->
        runCatching { activity.profiles.read(activity, key) }.getOrNull() ?: GameProfile.empty(key)
    }

    private fun store(profile: GameProfile, apply: () -> Unit) {
        activity.profiles.save(activity, profile.game, profile)
        apply()
    }

    private fun PageBuilder.profileOrNote() = profile().also { if (it == null) text("Reading the game…") }

    // Settings for all games

    private var late: Job? = null

    /** [slowly] is for a slider. It reports every step, and each new volume costs the emulator a new sound stream. */
    private fun changed(slowly: Boolean = false) {
        late?.cancel()
        if (!slowly) return activity.applySettings()
        late = scope.launch {
            delay(250)
            late = null
            activity.applySettings()
        }
    }

    private fun PageBuilder.setting(title: String, note: String?, key: String, fallback: String, vararg options: Pair<String, String>) {
        val value = settings.getString(key, fallback)
        choice(title, note, options.map { it.second }, options.indexOfFirst { it.first == value }) {
            settings.edit { putString(key, options[it].first) }
            changed()
        }
    }

    private fun PageBuilder.switch(title: String, note: String?, key: String, fallback: Boolean) =
        toggle(title, note, settings.getBoolean(key, fallback)) {
            settings.edit { putBoolean(key, it) }
            changed()
        }

    private fun settingsScreen(section: String?) = Press("Open") {
        activity.settingsLauncher.launch(Intent(activity, SettingsActivity::class.java).apply {
            if (section != null) putExtra(SettingsActivity.KEY_ENTRY_POINT, section)
        })
    }

    // Pages

    private fun PageBuilder.games() {
        val columns = maxOf(2, minOf(5, (width - 52) / 180))
        val cards = mutableListOf(card(icon, title, activity.game?.cart, rom?.developerName.orEmpty(), true,
            Press("Resume", R.drawable.menu_play, primary = true) { activity.closeMenu(model::resumeEmulator) }))
        recent.mapTo(cards) { entry ->
            card(entry.icon, entry.rom.config.customName ?: entry.rom.name, entry.cart, entry.rom.developerName, false,
                Press("Play", R.drawable.menu_play, primary = true, question = "Stop and play?") { play(entry.rom) })
        }
        val size = minOf(190, (width - 60) / columns - 10)
        for (group in cards.chunked(columns)) {
            val line = ui.row().apply { gravity = Gravity.CENTER_HORIZONTAL }
            for (view in group) line.addView(view, LinearLayout.LayoutParams(ui.dp(size), -1).apply {
                setMargins(ui.dp(5), 0, ui.dp(5), 0)
            })
            add(line, group.map(::stop))
        }
        buttons(*listOfNotNull(
            Press("Reset", question = "Reset now?") { activity.closeMenu(model::resetEmulator) },
            Press("Stop", question = "Stop the game?") { activity.closeMenu { model.exitEmulator() } },
            if (model.hasAchievements) Press("Achievements") { activity.closeMenu(model::openAchievements) } else null,
        ).toTypedArray())
    }

    private fun PageBuilder.card(icon: Bitmap?, name: String, cart: CartInfo?, maker: String, running: Boolean, press: Press): View {
        val button = button(press)
        val colon = name.indexOf(": ")
        fun TwinUi.line(value: String, size: Int, color: Int, bold: Boolean = false, lines: Int = 1) =
            label(value, size, color, bold).apply {
                gravity = Gravity.CENTER
                maxLines = lines
                ellipsize = android.text.TextUtils.TruncateAt.END
                setPadding(0, dp(1), 0, dp(1))
            }
        return with(ui) {
            column(10).apply {
                gravity = Gravity.CENTER_HORIZONTAL
                background = ripple(raised(radius = 14))
                foreground = ring(14)
                addView(picture(icon, 64), LinearLayout.LayoutParams(dp(64), dp(64)).apply { bottomMargin = dp(6) })
                if (colon > 0) addView(line(name.substring(0, colon + 1), 12, soft))
                addView(line(if (colon > 0) name.substring(colon + 2) else name, 15, ink, true, 2))
                val facts = listOfNotNull(cart?.region, cart?.size, if (running) "Running" else null)
                addView(Wrap(this@with, center = true, gap = 4).apply { facts.forEach { addView(badge(it)) } },
                    LinearLayout.LayoutParams(-1, -2).apply { setMargins(0, dp(4), 0, dp(4)) })
                addView(line(listOfNotNull(maker.ifBlank { null }, cart?.code).joinToString("  ·  "), 12, soft))
                addView(Space(context), LinearLayout.LayoutParams(1, 0, 1f))
                addView(button, LinearLayout.LayoutParams(-2, -2).apply { topMargin = dp(8) })
                contentDescription = name
                // The frame goes around the whole card.
                button.foreground = null
                setOnClickListener { button.performClick() }
            }
        }
    }

    private fun play(rom: Rom) = activity.closeMenu {
        activity.intent = EmulatorActivity.getRomEmulatorActivityIntent(activity, rom)
        model.relaunchWithNewArgs(LaunchArgs.RomObject(rom))
    }

    private fun loadSlots() = scope.launch {
        slots = model.getSaveStates()
        menu.refresh()
    }

    private fun PageBuilder.states() {
        val slots = slots ?: return text("Looking for states…").also { loadSlots() }
        if (slots.isEmpty()) return text("The folder for save states cannot be opened. Check it in the settings of the system.")
        if (!model.canLoadStates) text("Hardcore mode only allows saving.")
        else if (settings.getBoolean("enable_rewind", false)) {
            action("Rewind", "Pick a moment from the last ${rewindSeconds()} seconds",
                Press("Open") { activity.closeMenu(model::onOpenRewind) })
        }
        // The place where the game was left comes last, if there is one.
        for (group in slots.filter { it.exists || it.slot != SaveStateSlot.LEFT_OFF_SLOT }.chunked(if (wide) 2 else 1)) {
            val line = ui.row()
            val stops = group.flatMap { slot ->
                val (view, stops) = stateCard(slot)
                with(ui) { line.place(view, 1f) }
                stops
            }
            if (group.size == 1 && wide) with(ui) { line.place(Space(context), 1f) }
            add(line, stops, gap = 0)
        }
    }

    private fun PageBuilder.stateCard(slot: SaveStateSlot): Pair<View, List<Stop>> {
        val presses = listOfNotNull(
            if (slot.exists && model.canLoadStates) Press("Load", primary = true) {
                activity.closeMenu { model.loadStateFromSlot(slot) }
            } else null,
            if (slot.slot != SaveStateSlot.LEFT_OFF_SLOT) Press("Save", question = if (slot.exists) "Replace this state?" else null) {
                scope.launch {
                    model.saveStateToSlot(slot)
                    pictures.remove(slot.slot)
                    loadSlots()
                }
            } else null,
            if (slot.exists) Press("", R.drawable.menu_delete, question = "Delete this state?") {
                scope.launch {
                    runCatching { model.deleteSaveState(slot) }
                    loadSlots()
                }
            } else null,
        )
        val name = when (slot.slot) {
            SaveStateSlot.QUICK_SAVE_SLOT -> "Quick save"
            SaveStateSlot.LEFT_OFF_SLOT -> "Where you left off"
            else -> "Slot ${slot.slot}"
        }
        val date = slot.lastUsedDate?.let { DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.SHORT).format(it) }
        val words = words(name, date ?: "Empty")
        val buttons = presses.map { press ->
            button(press, words.ask).apply { contentDescription = "$name: ${press.label.ifEmpty { "Delete" }}" }
        }
        val view = with(ui) {
            row().apply {
                setPadding(dp(8), dp(8), dp(8), dp(8))
                background = raised(radius = 12)
                addView(statePicture(slot), LinearLayout.LayoutParams(dp(60), dp(90)))
                addView(column().apply {
                    setPadding(dp(12), 0, 0, 0)
                    addView(words.view)
                    addView(Wrap(this@with, gap = 6).apply { buttons.forEach(::addView) },
                        LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(6) })
                }, LinearLayout.LayoutParams(0, -2, 1f))
            }
        }
        return view to buttons.map(::stop)
    }

    /** Both screens, as they were when the state was saved. */
    private fun PageBuilder.statePicture(slot: SaveStateSlot): View = FrameLayout(ui.context).apply {
        background = ui.tile(0xff22262e.toInt(), 0xff22262e.toInt(), 8)
        clipToOutline = true
        val image = ImageView(context).apply { scaleType = ImageView.ScaleType.FIT_XY }
        if (!slot.exists) addView(ui.label("Empty", 11, 0xff9aa0ae.toInt()).apply {
            gravity = Gravity.CENTER
            setPadding(0, 0, 0, 0)
        }, ViewGroup.LayoutParams(-1, -1))
        addView(image, ViewGroup.LayoutParams(-1, -1))
        val uri = slot.screenshot ?: return@apply
        val known = pictures[slot.slot]?.takeIf { it.first == slot }?.second
        if (known != null) return@apply image.setImageBitmap(known)
        scope.launch {
            val picture = read(uri) ?: return@launch
            pictures[slot.slot] = slot to picture
            image.setImageBitmap(picture)
        }
    }

    private suspend fun read(uri: Uri): Bitmap? = withContext(Dispatchers.IO) {
        runCatching { activity.contentResolver.openInputStream(uri)?.use(BitmapFactory::decodeStream) }.getOrNull()
    }

    private fun rewindSeconds() = settings.getInt("rewind_window", 6) * 10

    private fun PageBuilder.display() {
        val panels = activity.panels
        val two = activity.hasPeer
        choice("Upper screen", if (two) "The picture on the upper panel. R3 swaps it for a moment" else "The picture on top. R3 swaps it for a moment",
            listOf("Top screen", "Touch screen"), if (activity.screensSwapped) 1 else 0) { value ->
            profile()?.let { store(it.with(Field.layout, value)) {} }
            if (activity.screensSwapped != (value == 1)) activity.swapScreen()
        }
        if (rom != null) widescreen()
        if (panels.enabled) toggle("Whole pixels", "All DS pixels get the same size. The border gets wider", panels.integer) {
            panels.toggleInteger()
            activity.updateDisplays(force = true)
        }
        if (!activity.canUseTwoPanels) return
        choice("Panels", "Play on both panels, or on one of them", listOf("Both", "One"), if (panels.single) 1 else 0) {
            if (it == 1) panels.singleScreen() else panels.bothPanels()
            activity.updateDisplays(force = true)
            // Nobody has said yet which panel is the upper one, or that panel is gone.
            if (it == 0 && !activity.hasPeer) activity.closeMenu(activity::identifyPanels)
        }
        if (two) action("Same size on both panels", "Line up the pictures by hand, across the hinge",
            Press("Adjust") { activity.closeMenu(activity::startCalibration) })
        action("Which panel is which", "If the upper and the lower picture are mixed up",
            Press("Assign") { activity.closeMenu(activity::identifyPanels) })
    }

    private fun PageBuilder.widescreen() {
        val game = activity.game
        val profile = profileOrNote() ?: return
        if (game == null) return
        if (game.key == HorizonCamera.game) return choice("Widescreen", "The camera of this test scene", listOf("4:3", "16:9"),
            if (HorizonCamera.enabled(profile)) 1 else 0) {
            store(profile.copy(cameraRule = if (it == 1) HorizonCamera.ID else null), activity::applyGraphics)
        }
        val best = game.widescreen?.best ?: 0
        val values = Widescreen.choices(best, canScale)
        val missing = "There is no patch for this version (${game.version})"
        if (values.size == 1) return info("Widescreen", "$missing, and Wide 3D needs OpenGL ES 3.1")
        choice("Widescreen", activity.widescreenStatus() ?: if (best == 0) "$missing. Wide 3D works without one" else
            "Shows more of the 3D world at the sides", values.map(Field.widescreen::describe),
            values.indexOf(Widescreen.effective(profile[Field.widescreen], best, canScale))) {
            store(profile.with(Field.widescreen, values[it]), activity::applyGraphics)
        }
    }

    private fun PageBuilder.graphics() {
        val profile = profileOrNote() ?: return
        fun set(field: Field, value: Int) = store(profile.with(field, value), activity::applyGraphics)
        choice("Picture", "Original is the plain DS picture, to compare. It is never saved", listOf("Original", "Enhanced"),
            if (model.showingOriginal) 0 else 1) { activity.applyGraphics(original = it == 0) }
        if (canScale) choice("3D resolution", "Auto follows the video settings for all games", listOf("Auto") + (1..8).map { "$it×" },
            profile[Field.scale3d]) { set(Field.scale3d, it) }
        else info("3D resolution", "1×. More needs OpenGL ES 3.1")
        val filters = listOf("Auto", "Pixels", "Smooth", "Sharp")
        choice("Top screen filter", "How the picture is enlarged", filters, profile[Field.topFilter]) { set(Field.topFilter, it) }
        choice("Touch screen filter", null, filters, profile[Field.touchFilter]) { set(Field.touchFilter, it) }
        action("Video settings", "What Auto means, and the renderer. For all games", settingsScreen(SettingsActivity.VIDEO))
        info("Speed", activity.graphicsSummary())
    }

    private fun PageBuilder.sound() {
        section("For all games")
        switch("Sound", null, "sound_enabled", true)
        slider("Volume", null, 0..100, 5, (settings.getInt("volume", 256) * 100 / 256f).roundToInt(), { "$it%" }) {
            settings.edit { putInt("volume", (it * 256 / 100f).roundToInt()) }
            changed(slowly = true)
        }
        setting("Interpolation", "Makes the sounds of the DS smoother", "audio_interpolation", "none",
            "none" to "Off", "linear" to "Linear", "cosine" to "Cosine", "cubic" to "Cubic")
        setting("Bit depth", "A DS plays 10 bits, a DSi 16", "audio_bitrate", "auto",
            "auto" to "Auto", "bit10" to "10 bit", "bit16" to "16 bit")
        if (activity.resources.getBoolean(R.bool.settings_audio_latency_enabled)) setting("Delay", "Shorter needs more power",
            "audio_latency", "medium", "low" to "Short", "medium" to "Medium", "high" to "Long")
        setting("Microphone", "Blow pretends that you blow into it", "mic_source", "blow",
            "none" to "Off", "blow" to "Blow", "device" to "This device")
    }

    private fun moveStick(x: Float, y: Float): Boolean = preview?.stick(x, y) != null

    private fun PageBuilder.controls() {
        preview = null
        val profile = if (rom == null) null else profileOrNote()
        fun set(field: Field, value: Int) = profile()?.let { store(it.with(field, value), activity::applyControls) }
        if (profile != null) {
            val steering = profile[Field.steering] == 1
            choice("Left stick", if (steering) "The stylus follows the stick inside the circle" else null, listOf("Game", "Stylus"),
                profile[Field.steering]) { set(Field.steering, it) }
            if (steering) {
                side = steeringPreview(::set)
                for ((field, note) in listOf(Field.centerX to "Where the stylus rests", Field.centerY to null,
                    Field.radius to "How far it goes", Field.deadZone to "How far the stick moves before it counts",
                    Field.curve to "Above 100% is finer near the center")) {
                    val percent = field == Field.deadZone || field == Field.curve
                    slider(field.title.substringBefore(" ·"), note, field.range, if (field == Field.curve) 10 else if (percent) 1 else 2,
                        profile[field], { if (percent) "$it%" else "$it" }) {
                        set(field, it)
                        preview?.invalidate()
                    }
                }
            }
            choice("Right stick", null, listOf("Game", "Cursor"), profile[Field.cursor]) { set(Field.cursor, it) }
            if (profile[Field.cursor] == 1) choice("Cursor touches with", null, Field.press.labels.asList(), profile[Field.press]) {
                set(Field.press, it)
            }
            choice("Lower panel as a pad", "While the touch screen is on the upper panel", Field.pad.labels.asList(), profile[Field.pad]) {
                set(Field.pad, it)
            }
        }
        if (activity.panels.enabled) toggle("Average fingers", "Two fingers put the stylus between them", activity.panels.average) {
            activity.panels.toggleAverage()
        }
        action("Buttons", "What each button of the pad does. For all games", settingsScreen(SettingsActivity.INPUT))
    }

    private fun PageBuilder.steeringPreview(set: (Field, Int) -> Unit): View {
        val view = StickPreview(ui) { profile() ?: GameProfile.empty(requireNotNull(activity.game).key) }
        preview = view
        view.moved = { x, y, done ->
            set(Field.centerX, x)
            set(Field.centerY, y)
            if (done) menu.refresh()
        }
        view.picture = touchPicture
        if (touchPicture == null) scope.launch {
            touchPicture = model.takeTouchPicture()
            preview?.picture = touchPicture
        }
        return with(ui) {
            column(10).apply {
                // A low panel makes the picture smaller, not the words.
                addView(view, LinearLayout.LayoutParams(-1, 0, 1f))
                addView(label("Try the left stick, or tap the picture to move the center", 13, soft).apply { gravity = Gravity.CENTER })
            }
        }
    }

    private fun PageBuilder.cheats() {
        if (!model.canCheat) return text("Hardcore mode does not allow cheats.")
        val on = settings.getBoolean("cheats_enabled", false)
        toggle("Cheats", if (on) "For all games" else "For all games. While this is off, no code counts", on) {
            settings.edit { putBoolean("cheats_enabled", it) }
            changed()
            model.onCheatsChanged()
        }
        action("Cheat list", "Add, edit or delete the codes of this game", Press("Open") {
            scope.launch {
                val info = model.getRunningRomInfo() ?: return@launch
                cheats = null
                activity.cheatsLauncher.launch(Intent(activity, CheatsActivity::class.java)
                    .putExtra(CheatsActivity.KEY_ROM_INFO, RomInfoParcelable.fromRomInfo(info)))
            }
        })
        val folders = cheats
        if (folders == null) {
            text("Looking for cheats…")
            scope.launch {
                cheats = model.getCheats()
                openFolder = cheats?.singleOrNull()?.id
                menu.refresh()
            }
            return
        }
        if (folders.all { it.cheats.isEmpty() }) text("There are no cheats for this game yet. The settings can import a cheat file.")
        for (folder in folders.filter { it.cheats.isNotEmpty() }) {
            val open = folder.id == openFolder
            action(folder.name, "${folder.cheats.count { it.enabled }} of ${folder.cheats.size} on", Press(if (open) "Close" else "Show") {
                openFolder = if (open) null else folder.id
                menu.refresh()
            })
            if (open) for (cheat in folder.cheats) toggle(cheat.name, cheat.description?.ifBlank { null }, cheat.enabled) { enabled ->
                cheats = folders.map { other ->
                    other.copy(cheats = other.cheats.map { if (it.id == cheat.id) it.copy(enabled = enabled) else it })
                }
                scope.launch { model.switchCheat(cheat, enabled) }
            }
        }
    }

    private fun PageBuilder.packs() {
        val profile = profileOrNote() ?: return
        if (!canScale) return text("HD packs need OpenGL ES 3.1.")
        fun use(id: String?) = store(profile.copy(assetPackId = id)) {
            packNews = null
            activity.applyGraphics()
            menu.refresh()
        }
        fun use(chosen: Boolean, id: String?) = if (chosen) Press("In use", primary = true) {} else Press("Use") { use(id) }
        val installed = activity.packs.installed(profile.game).map { it.manifest }
        val current = installed.find { it.id == profile.assetPackId }
        action("Original art", "The pictures of the game itself", use(current == null, null))
        for (pack in installed) action(pack.name, describe(pack), use(pack === current, pack.id),
            Press("", R.drawable.menu_delete, question = "Delete this pack?") {
                activity.packs.remove(PackRef(profile.game, pack.id))
                if (pack === current) use(null) else menu.refresh()
            })
        action("Import a pack", if (importing) "Checking and copying the images…" else packNews ?: "A zip file that was made for this game",
            Press("Choose file") { if (!importing) activity.packPicker.launch(arrayOf("*/*")) })
    }

    private fun describe(pack: PackManifest) = listOfNotNull(
        pack.textures.size.takeIf { it > 0 }?.let { "$it textures" },
        pack.fonts.sumOf { it.glyphs.size }.takeIf { it > 0 }?.let { "$it letters" },
        pack.author.ifBlank { null }?.let { "by $it" },
    ).joinToString("  ·  ")

    fun importPack(uri: Uri) {
        val key = activity.game?.key ?: return
        scope.launch {
            importing = true
            menu.refresh()
            try {
                val pack = withContext(Dispatchers.IO) {
                    val job = currentCoroutineContext()
                    requireNotNull(activity.contentResolver.openInputStream(uri)) { "Cannot open this file" }
                        .use { activity.packs.install(it, key) { job.ensureActive() } }
                }
                profile()?.let { store(it.copy(assetPackId = pack.manifest.id), activity::applyGraphics) }
                packNews = "${pack.manifest.name} is installed and in use"
            } catch (cancel: CancellationException) {
                throw cancel
            } catch (error: Exception) {
                packNews = "Refused: ${error.message?.take(100)}"
            }
            importing = false
            menu.refresh()
        }
    }

    private var profileNews: String? = null

    private fun PageBuilder.system() {
        setting("Fast forward", null, "fast_forward_speed_multiplier", "-1",
            "1.5" to "1.5×", "2" to "2×", "3" to "3×", "4" to "4×", "8" to "8×", "-1" to "Max")
        switch("Continue where you left off", "At the next start of a game. To start over, press Reset in the Games tab",
            "continue_where_left_off", true)
        switch("Rewind", "Remembers the last ${rewindSeconds()} seconds", "enable_rewind", false)
        setting("Speed display", "In a corner of the picture", "fps_counter_position", "hidden", "hidden" to "Off",
            "top_left" to "↖", "top_center" to "↑", "top_right" to "↗",
            "bottom_left" to "↙", "bottom_center" to "↓", "bottom_right" to "↘")
        toggle("Dark look", null, ui.dark) {
            ui.toggleTheme()
            activity.mountMenu()
        }
        profile()?.let { profile ->
            action("Game profile", profileNews ?: "All choices for this game, as a file to keep or to share",
                Press("Import") { activity.profilePicker.launch(arrayOf("*/*")) },
                Press("Export") { activity.profileSaver.launch("Twinleaf-${profile.game.sha256.take(10)}.json") },
                Press("Reset", question = "Reset this profile?") {
                    activity.profiles.save(activity, profile.game, null)
                    profileNews = "This game uses the defaults now"
                    activity.applyProfile()
                    menu.refresh()
                })
        }
        action("All settings", "Folders, system files, achievements, layouts and more", settingsScreen(null))
    }

    fun importProfile(uri: Uri) = news("Import") { key ->
        val profile = withContext(Dispatchers.IO) {
            requireNotNull(activity.contentResolver.openInputStream(uri)).use { GameProfile.read(it, key) }
        }
        store(profile, activity::applyProfile)
        "The profile is in use"
    }

    fun exportProfile(uri: Uri) = news("Export") {
        val bytes = requireNotNull(profile()).encode().encodeToByteArray()
        withContext(Dispatchers.IO) { requireNotNull(activity.contentResolver.openOutputStream(uri, "wt")).use { it.write(bytes) } }
        "The profile is saved"
    }

    private fun news(what: String, run: suspend (me.magnum.melonds.profiles.GameKey) -> String) {
        val key = activity.game?.key ?: return
        scope.launch {
            profileNews = try {
                run(key)
            } catch (cancel: CancellationException) {
                throw cancel
            } catch (error: Exception) {
                "$what refused: ${error.message?.take(100)}"
            }
            menu.refresh()
        }
    }
}
