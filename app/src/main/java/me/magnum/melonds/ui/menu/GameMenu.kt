package me.magnum.melonds.ui.menu

import android.content.Intent
import android.content.SharedPreferences
import android.content.res.Configuration
import android.graphics.Bitmap
import android.net.Uri
import android.view.ContextThemeWrapper
import android.view.Gravity
import android.view.LayoutInflater
import android.view.MotionEvent
import android.view.View
import android.view.WindowManager
import android.widget.LinearLayout
import androidx.activity.ComponentActivity
import androidx.appcompat.app.AlertDialog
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
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import me.magnum.melonds.R
import me.magnum.melonds.databinding.DialogTextInputBinding
import me.magnum.melonds.domain.model.CheatFolder
import me.magnum.melonds.domain.model.SaveStateSlot
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.impl.layout.OnePanel
import me.magnum.melonds.impl.layout.ThorSettings
import me.magnum.melonds.impl.system.CrashReport
import me.magnum.melonds.packs.PackManifest
import me.magnum.melonds.packs.PackRef
import me.magnum.melonds.parcelables.RomInfoParcelable
import me.magnum.melonds.profiles.Field
import me.magnum.melonds.profiles.GameIdentity
import me.magnum.melonds.profiles.GameKey
import me.magnum.melonds.profiles.GameProfile
import me.magnum.melonds.profiles.HorizonCamera
import me.magnum.melonds.profiles.StickPreview
import me.magnum.melonds.profiles.TwinUi
import me.magnum.melonds.profiles.Widescreen
import me.magnum.melonds.profiles.supportsScaled3D
import me.magnum.melonds.ui.cheats.CheatsActivity
import me.magnum.melonds.ui.settings.SettingsActivity
import java.text.DateFormat
import java.util.Date
import kotlin.math.roundToInt

/**
 * The pages that a running game and a game in the library have in common. A page stores a change at once. The functions
 * whose names start with "apply" tell a running game about it. Any other game finds it at its next start.
 */
internal abstract class GameMenu(
    private val host: ComponentActivity,
    protected val data: GameData,
    private val results: MenuResults<*>,
) {
    protected val settings: SharedPreferences = PreferenceManager.getDefaultSharedPreferences(host)
    protected val panels = ThorSettings(host)
    protected val scope = MainScope()
    protected val canScale = host.supportsScaled3D()

    /** Null for the DS's own menu. */
    protected abstract val rom: Rom?
    /** Null as long as the file of the game has not been read. */
    protected abstract val game: GameIdentity?
    protected abstract val menu: TabbedMenu
    /** How many letters of the game the app can draw again. Null as long as it does not know that. */
    protected abstract val letters: Int?

    // Hardcore mode allows neither.
    protected abstract val canLoadStates: Boolean
    protected abstract val canCheat: Boolean

    protected open fun applySettings() {}
    protected open fun applyPanels() {}
    protected open fun applyControls() {}
    protected open fun applyGraphics() {}
    protected open fun applyProfile() {}
    protected open fun applyCheats() {}
    protected abstract fun applyLook()

    fun mount(other: MenuPanel?, share: Boolean = false) = menu.mount(other, share)
    fun refresh() = menu.refresh()
    fun onKey(code: Int, repeated: Boolean) = menu.onKey(code, repeated)
    fun onKeyUp(code: Int) = menu.onKeyUp(code)
    fun letGo() = menu.letGo()
    fun onMotion(event: MotionEvent) = menu.onMotion(event)

    fun close() {
        if (late?.isActive == true) applySettings()
        scope.cancel()
        menu.close()
    }

    fun onSettings() {
        applySettings()
        menu.refresh()
    }

    /** Reads again what can be different after the menu was out of sight. */
    open fun reload() {
        cheats = null
        touchPicture = null
        loadSlots()
    }

    fun onCheats() {
        applyCheats()
        menu.refresh()
    }

    // The game's profile. Without the identity of its file nothing can be stored for it yet.

    protected fun profile(): GameProfile? = game?.key?.let { key ->
        runCatching { data.profiles.read(host, key) }.getOrNull() ?: GameProfile.empty(key)
    }

    private fun store(profile: GameProfile, apply: () -> Unit) {
        data.profiles.save(host, profile.game, profile)
        apply()
    }

    /** What a page says instead of the settings that need [game]. */
    protected open fun describeMissingGame() = "Reading the game…"

    /** Waits until [game] is known. */
    protected open suspend fun findGame(): GameIdentity? = game

    protected fun PageBuilder.profileOrNote() = profile().also { if (it == null) text(describeMissingGame()) }

    /** Whether [game] will be there in a moment. A page waits for that with the rest, so that nothing moves under the pad. */
    protected open val findingGame get() = false

    // Settings for all games

    private var late: Job? = null

    /** [slowly] is for a slider. It reports every step, and each new volume costs the emulator a new sound stream. */
    private fun changed(slowly: Boolean = false) {
        late?.cancel()
        if (!slowly) return applySettings()
        late = scope.launch {
            delay(250)
            late = null
            applySettings()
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
        results.settings.launch(Intent(host, SettingsActivity::class.java).apply {
            if (section != null) putExtra(SettingsActivity.KEY_ENTRY_POINT, section)
        })
    }

    protected fun rewindSeconds() = settings.getInt("rewind_window", 6) * 10

    // States

    /** Null until they have been read. */
    protected var slots: List<SaveStateSlot>? = null
        private set
    private val pictures = mutableMapOf<Int, Pair<Date?, Bitmap>>()

    protected fun loadSlots() = scope.launch {
        slots = rom?.let { data.states(it) }.orEmpty()
        menu.refresh()
    }

    /** All states, or null after a note why there are none to show. */
    protected fun PageBuilder.slotsOrNote(): List<SaveStateSlot>? {
        val slots = slots
        if (slots == null) {
            text("Looking for states…")
            loadSlots()
        } else if (slots.isEmpty()) {
            text("The folder for save states cannot be opened. Check it in the settings of the system.")
        }
        return slots?.ifEmpty { null }
    }

    protected fun forgetPicture(slot: SaveStateSlot) = pictures.remove(slot.slot)

    /** The newest state comes first, and [first] before all of them. [presses] are the buttons of each. */
    protected fun PageBuilder.stateCards(states: List<SaveStateSlot>, first: StateCard? = null, presses: (SaveStateSlot) -> List<Press>) =
        // The app keeps the place where the game was left by itself, so that one does not count as the newest.
        stateCards(listOfNotNull(first) + states.sortedWith(compareBy<SaveStateSlot> { it.slot == SaveStateSlot.LEFT_OFF_SLOT }
            .thenByDescending { it.lastUsedDate }).map { slot ->
            val date = describe(slot.lastUsedDate)
            stateCard("${slot.slot}", statePicture(slot), slot.name ?: describe(slot),
                listOfNotNull(if (slot.name != null) describe(slot) else null, date).joinToString("  ·  "), presses(slot))
        })

    protected fun describe(slot: SaveStateSlot) = when (slot.slot) {
        SaveStateSlot.QUICK_SAVE_SLOT -> "Quick save"
        SaveStateSlot.LEFT_OFF_SLOT -> "Where you left off"
        else -> "Slot ${slot.slot}"
    }

    protected fun describe(date: Date?): String? =
        date?.let(DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.SHORT)::format)

    protected fun deletion(slot: SaveStateSlot) = Press("", R.drawable.menu_delete, question = "Delete this state?", says = "Delete") {
        scope.launch {
            rom?.let { runCatching { data.deleteState(it, slot) } }
            loadSlots()
        }
    }

    protected fun naming(slot: SaveStateSlot) = if (!slot.canHaveName) null else Press("", R.drawable.menu_edit, says = "Rename") {
        askName("Name of ${describe(slot)}", slot.name.orEmpty(), if (slot.name != null) "No name" else null) { name ->
            scope.launch {
                rom?.let { data.nameState(it, slot, name) }
                loadSlots()
            }
        }
    }

    /** The question is on the panel with the keyboard. [without] is the button for no name, and null is what it gives. */
    protected fun askName(question: String, old: String, without: String?, use: (String?) -> Unit) {
        // The lower panel does not lie under a question that is open on the upper one.
        if (!host.hasWindowFocus()) return
        // What Android draws has to fit the look of the menu, also over a game.
        val look = ContextThemeWrapper(host, R.style.LibraryTheme).apply {
            val night = if (TwinUi(host).dark) Configuration.UI_MODE_NIGHT_YES else Configuration.UI_MODE_NIGHT_NO
            applyOverrideConfiguration(Configuration().apply {
                fontScale = 0f
                uiMode = host.resources.configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK.inv() or night
            })
        }
        val field = DialogTextInputBinding.inflate(LayoutInflater.from(look))
        field.editText.setText(old)
        field.editText.selectAll()
        AlertDialog.Builder(look)
            .setTitle(question)
            .setView(field.root)
            .setPositiveButton(R.string.ok) { _, _ -> use(field.editText.text.toString().trim().ifEmpty { null }) }
            .setNegativeButton(R.string.cancel, null)
            .apply { if (without != null) setNeutralButton(without) { _, _ -> use(null) } }
            .create().apply {
                window?.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_VISIBLE)
                show()
            }
        field.editText.requestFocus()
    }

    /** What the state shows. It comes a moment later. */
    protected fun PageBuilder.statePicture(slot: SaveStateSlot, radius: Int = 12): View = ScreenPicture(ui, radius).apply {
        val known = pictures[slot.slot]?.takeIf { it.first == slot.lastUsedDate }?.second
        if (known != null) image.setImageBitmap(known) else scope.launch { picture(slot)?.let(image::setImageBitmap) ?: image.sign(ui) }
    }

    private suspend fun picture(slot: SaveStateSlot): Bitmap? =
        rom?.let { data.picture(it, slot, 480) }?.also { pictures[slot.slot] = slot.lastUsedDate to it }

    // Display

    /** Whether the game has a panel for each screen. */
    protected abstract val two: Boolean

    /** The part of a profile that says which screen comes first. */
    protected val firstScreen
        get() = if (panels.enabled && !two && panels.one.kind == OnePanel.Kind.LARGE) Field.large else Field.layout

    /** How often the pictures of the game are turned clockwise by a quarter. */
    private val quarters get() = if (panels.enabled && !two) profile()?.get(Field.turn) ?: 0 else 0

    /** Where the screens are. [touch] tells if the touch screen comes first now, and [pick] changes that in a running game. */
    protected fun PageBuilder.screens(touch: Boolean, pick: (Boolean) -> Unit) {
        fun first(title: String, place: String) = choice(title, "$place. R3 swaps it for a moment", listOf("Top screen", "Touch screen"),
            if (touch) 1 else 0) { value ->
            profile()?.let { store(it.with(firstScreen, value)) {} }
            pick(value == 1)
        }
        if (two) return first("Upper screen", "The picture on the upper panel")
        if (!panels.enabled) return first("Upper screen", "The picture on top")
        val one = panels.one
        fun use(next: OnePanel) {
            panels.one = next
            applyPanels()
        }
        choice("Screens", "How both share this panel. For all games", listOf("One large", "Stacked", "Side by side"), one.kind.ordinal) {
            use(one.copy(kind = OnePanel.Kind.entries[it]))
        }
        if (one.kind == OnePanel.Kind.LARGE) {
            first("Large screen", if (one.small > 0) "The other one is small" else "The other one is hidden")
            choice("Small screen", "It lies over a corner of the panel", listOf("Off", "S", "M", "L"), one.small) { use(one.copy(small = it)) }
            if (one.small > 0) choice("Corner", null, listOf("↖", "↗", "↙", "↘"), one.corner) { use(one.copy(corner = it)) }
        } else {
            // The turn takes the first screen to another side.
            val sides = listOf("Upper" to "on top", "Right" to "on the right", "Lower" to "below", "Left" to "on the left")
            val (side, place) = sides[((if (one.kind == OnePanel.Kind.STACKED) 0 else 3) + quarters) % 4]
            first("$side screen", "The picture $place")
            val gaps = listOf(0, 8, 16, 32, 64, 96)
            choice("Gap", "Between the screens, in DS pixels. A DS has about 90", gaps.map { "$it" }, gaps.indexOf(one.gap)) {
                use(one.copy(gap = gaps[it]))
            }
        }
        profile()?.let { profile ->
            choice("Turn", "Both screens together. Most games that are held like a book need 270°", Field.turn.labels.asList(), profile[Field.turn]) {
                store(profile.with(Field.turn, it), ::applyPanels)
            }
        }
    }

    protected fun PageBuilder.wholePixels() {
        if (panels.enabled) toggle("Whole pixels", "All DS pixels get the same size. The border gets wider", panels.integer) {
            panels.toggleInteger()
            applyPanels()
        }
    }

    protected fun PageBuilder.panelChoice(both: () -> Unit = {}) =
        choice("Panels", "Play on both panels, or on one of them", listOf("Both", "One"), if (panels.single) 1 else 0) {
            if (it == 1) panels.singleScreen() else panels.bothPanels()
            applyPanels()
            if (it == 0) both()
        }

    /** What widescreen is doing in a running game. */
    protected open fun widescreenStatus(): String? = null

    protected fun PageBuilder.widescreen() {
        val profile = profileOrNote() ?: return
        val game = game ?: return
        if (game.key == HorizonCamera.game) return choice("Widescreen", "The camera of this test scene", listOf("4:3", "16:9"),
            if (HorizonCamera.enabled(profile)) 1 else 0) {
            store(profile.copy(cameraRule = if (it == 1) HorizonCamera.ID else null), ::applyGraphics)
        }
        val best = game.widescreen?.best ?: 0
        val values = Widescreen.choices(best, canScale)
        val missing = "There is no patch for this version (${game.version})"
        if (values.size == 1) return info("Widescreen", "$missing, and Wide 3D needs OpenGL ES 3.1")
        fun note() = widescreenStatus() ?: if (best == 0) "$missing. Wide 3D works without one" else "Shows more of the 3D world at the sides"
        choice("Widescreen", note(), values.map(Field.widescreen::describe),
            values.indexOf(Widescreen.effective(profile[Field.widescreen], best, canScale)), ::note) {
            store(profile.with(Field.widescreen, values[it]), ::applyGraphics)
        }
    }

    protected fun PageBuilder.drawing(profile: GameProfile) {
        fun set(field: Field, value: Int) = store(profile.with(field, value), ::applyGraphics)
        if (canScale) choice("3D resolution", "Auto follows the video settings for all games", listOf("Auto") + (1..8).map { "$it×" },
            profile[Field.scale3d]) { set(Field.scale3d, it) }
        else info("3D resolution", "1×. More needs OpenGL ES 3.1")
        if (canScale) choice("Textures", "Smooth and Sharp draw the surfaces of the 3D world without coarse pixels", Field.textures.labels.asList(),
            profile[Field.textures]) { set(Field.textures, it) }
        if (canScale) when (letters) {
            null -> info("Letters", "The app looks for letters that it can draw again when the game starts")
            0 -> info("Letters", "They stay as they are, because the app cannot read them in the file of this game")
            else -> choice("Letters", "Smooth has no stairs. Remastered has new letters, and Re-Game makes them as thick as the game's. All need 2× or more", Field.letters.labels.asList(),
                profile[Field.letters]) { set(Field.letters, it) }
        }
        if (canScale) choice("Soft shadows", "Darkens the corners and edges where surfaces meet", Field.shadows.labels.asList(),
            profile[Field.shadows]) { set(Field.shadows, it) }
        if (canScale) choice("Rim light", "A thin light along the edges of figures and objects", Field.rim.labels.asList(),
            profile[Field.rim]) { set(Field.rim, it) }
        if (canScale) choice("Sun shadows", "Things throw a shadow on the ground. May not fit every game", Field.sun.labels.asList(),
            profile[Field.sun]) { set(Field.sun, it) }
        val filters = listOf("Auto", "Pixels", "Smooth", "Sharp")
        choice("Top screen filter", "How the picture is enlarged", filters, profile[Field.topFilter]) { set(Field.topFilter, it) }
        choice("Touch screen filter", null, filters, profile[Field.touchFilter]) { set(Field.touchFilter, it) }
        action("Video settings", "What Auto means, and the renderer. For all games", settingsScreen(SettingsActivity.VIDEO))
    }

    protected fun PageBuilder.sound() {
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
        if (host.resources.getBoolean(R.bool.settings_audio_latency_enabled)) setting("Delay", "Shorter needs more power",
            "audio_latency", "medium", "low" to "Short", "medium" to "Medium", "high" to "Long")
        setting("Microphone", "Blow pretends that you blow into it", "mic_source", "blow",
            "none" to "Off", "blow" to "Blow", "device" to "This device")
    }

    // Controls

    private var preview: StickPreview? = null
    private var touchPicture: Bitmap? = null

    /** The touch screen of the game, to put the stylus on. */
    protected abstract suspend fun takeTouchPicture(): Bitmap?

    protected fun moveStick(x: Float, y: Float): Boolean = preview?.stick(x, y) != null

    protected fun PageBuilder.controls() {
        preview = null
        val profile = if (rom == null) null else profileOrNote()
        if (findingGame) return
        fun set(field: Field, value: Int) = profile()?.let { store(it.with(field, value), ::applyControls) }
        if (profile != null) {
            val steering = profile[Field.steering] == 1
            choice("Left stick", if (steering) "The stylus follows the stick inside the circle" else null, listOf("Game", "Stylus"),
                profile[Field.steering]) { set(Field.steering, it) }
            if (steering) {
                if (whole) side = steeringPreview(profile.game, ::set)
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
        if (panels.enabled) toggle("Average fingers", "Two fingers put the stylus between them", panels.average) {
            panels.toggleAverage()
            applyPanels()
        }
        action("Buttons", "What each button of the pad does. For all games", settingsScreen(SettingsActivity.INPUT))
    }

    private fun PageBuilder.steeringPreview(key: GameKey, set: (Field, Int) -> Unit): View {
        val view = StickPreview(ui, quarters) { profile() ?: GameProfile.empty(key) }
        preview = view
        view.moved = { x, y, done ->
            set(Field.centerX, x)
            set(Field.centerY, y)
            if (done) menu.refresh()
        }
        view.picture = touchPicture
        if (touchPicture == null) scope.launch {
            touchPicture = takeTouchPicture()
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

    // Cheats

    private var cheats: List<CheatFolder>? = null
    private var openFolder: Long? = null

    protected fun PageBuilder.cheats() {
        val rom = rom ?: return
        if (!canCheat) return text("Hardcore mode does not allow cheats.")
        val on = settings.getBoolean("cheats_enabled", false)
        toggle("Cheats", if (on) "For all games" else "For all games. While this is off, no code counts", on) {
            settings.edit { putBoolean("cheats_enabled", it) }
            changed()
            applyCheats()
        }
        action("Cheat list", "Add, edit or delete the codes of this game", Press("Open") {
            scope.launch {
                val info = data.info(rom) ?: return@launch
                cheats = null
                results.cheats.launch(Intent(host, CheatsActivity::class.java)
                    .putExtra(CheatsActivity.KEY_ROM_INFO, RomInfoParcelable.fromRomInfo(info)))
            }
        })
        val folders = cheats
        if (folders == null) {
            text("Looking for cheats…")
            scope.launch {
                cheats = data.cheats(rom)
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
                scope.launch {
                    data.switchCheat(cheat, enabled)
                    applyCheats()
                }
            }
        }
    }

    // Packs

    private var packNews: String? = null
    private var importing = false

    protected fun PageBuilder.packs() {
        val profile = profileOrNote() ?: return
        if (!canScale) return text("HD packs need OpenGL ES 3.1.")
        fun use(id: String?) = store(profile.copy(assetPackId = id)) {
            packNews = null
            applyGraphics()
            menu.refresh()
        }
        fun use(chosen: Boolean, id: String?) = if (chosen) Press("In use", primary = true) {} else Press("Use") { use(id) }
        val installed = data.packs.installed(profile.game).map { it.manifest }
        val current = installed.find { it.id == profile.assetPackId }
        action("Original art", "The pictures of the game itself", use(current == null, null))
        for (pack in installed) action(pack.name, describe(pack), use(pack === current, pack.id),
            Press("", R.drawable.menu_delete, question = "Delete this pack?", says = "Delete") {
                data.packs.remove(PackRef(profile.game, pack.id))
                if (pack === current) use(null) else menu.refresh()
            })
        action("Import a pack", if (importing) "Checking and copying the images…" else packNews ?: "A zip file that was made for this game",
            Press("Choose file") { if (!importing) results.pack.launch(arrayOf("*/*")) })
    }

    private fun describe(pack: PackManifest) = listOfNotNull(
        pack.textures.size.takeIf { it > 0 }?.let { "$it textures" },
        pack.fonts.sumOf { it.glyphs.size }.takeIf { it > 0 }?.let { "$it letters" },
        pack.author.ifBlank { null }?.let { "by $it" },
    ).joinToString("  ·  ")

    fun importPack(uri: Uri) {
        scope.launch {
            val key = findGame()?.key ?: return@launch
            importing = true
            menu.refresh()
            try {
                val pack = withContext(Dispatchers.IO) {
                    val job = currentCoroutineContext()
                    requireNotNull(host.contentResolver.openInputStream(uri)) { "Cannot open this file" }
                        .use { data.packs.install(it, key) { job.ensureActive() } }
                }
                profile()?.let { store(it.copy(assetPackId = pack.manifest.id), ::applyGraphics) }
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

    // System

    private var profileNews: String? = null

    /** [startOver] is the way back to the beginning of a game that goes on where it was left. */
    protected fun PageBuilder.system(startOver: String) {
        setting("Fast forward", null, "fast_forward_speed_multiplier", "-1",
            "1.5" to "1.5×", "2" to "2×", "3" to "3×", "4" to "4×", "8" to "8×", "-1" to "Max")
        switch("Continue where you left off", "At the next start of a game. To start over, $startOver", "continue_where_left_off", true)
        switch("Rewind", "Remembers the last ${rewindSeconds()} seconds", "enable_rewind", false)
        setting("Speed display", "In a corner of the picture", "fps_counter_position", "hidden", "hidden" to "Off",
            "top_left" to "↖", "top_center" to "↑", "top_right" to "↗",
            "bottom_left" to "↙", "bottom_center" to "↓", "bottom_right" to "↘")
        toggle("Dark look", null, ui.dark) {
            ui.toggleTheme()
            applyLook()
        }
        if (rom != null) profileOrNote()?.let { profile ->
            action("Game profile", profileNews ?: "All choices for this game, as a file to keep or to share",
                Press("Import") { results.profile.launch(arrayOf("*/*")) },
                Press("Export") { results.profileCopy.launch("Twinleaf-${profile.game.sha256.take(10)}.json") },
                Press("Reset", question = "Reset this profile?") {
                    data.profiles.save(host, profile.game, null)
                    profileNews = "This game uses the defaults now"
                    applyProfile()
                    menu.refresh()
                })
        }
        if (findingGame) return
        action("All settings", "Folders, system files, achievements, layouts and more", settingsScreen(null))
        for (record in listOfNotNull(lastCrash, reports.lastProblem())) {
            action(record.title, "${describe(record.time)}  ·  ${record.kind}", Press("Show") { show(record) })
        }
    }

    private val reports = CrashReport(host)
    private val lastCrash by lazy { reports.lastCrash() }

    /** What somebody who looks for the reason needs to know. The owner sees all of it before it goes anywhere. */
    private fun show(record: CrashReport.Record) {
        // The lower panel does not lie under a window that is open on the upper one.
        if (host.hasWindowFocus()) scope.launch {
            val text = withContext(Dispatchers.IO) { reports.text(record) }
            AlertDialog.Builder(host).setTitle(record.title).setMessage(text)
                .setPositiveButton("Share") { _, _ ->
                    host.startActivity(Intent.createChooser(Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, text), null))
                }
                .setNegativeButton("Close", null)
                .show().getButton(AlertDialog.BUTTON_POSITIVE).requestFocus()
        }
    }

    fun importProfile(uri: Uri) = news("Import") { key ->
        val profile = withContext(Dispatchers.IO) {
            requireNotNull(host.contentResolver.openInputStream(uri)).use { GameProfile.read(it, key) }
        }
        store(profile, ::applyProfile)
        "The profile is in use"
    }

    fun exportProfile(uri: Uri) = news("Export") {
        val bytes = requireNotNull(profile()).encode().encodeToByteArray()
        withContext(Dispatchers.IO) { requireNotNull(host.contentResolver.openOutputStream(uri, "wt")).use { it.write(bytes) } }
        "The profile is saved"
    }

    private fun news(what: String, run: suspend (GameKey) -> String) {
        scope.launch {
            val key = findGame()?.key ?: return@launch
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
