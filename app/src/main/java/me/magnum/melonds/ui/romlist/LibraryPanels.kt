package me.magnum.melonds.ui.romlist

import android.app.Presentation
import android.graphics.Bitmap
import android.hardware.display.DisplayManager
import android.net.Uri
import android.os.SystemClock
import android.util.LruCache
import android.view.Display
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.Window
import android.view.WindowManager
import android.widget.FrameLayout
import androidx.activity.OnBackPressedCallback
import androidx.core.content.ContextCompat
import androidx.core.graphics.Insets
import androidx.core.graphics.drawable.toBitmap
import androidx.core.graphics.drawable.toDrawable
import androidx.lifecycle.LifecycleOwner
import androidx.lifecycle.lifecycleScope
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.withTimeoutOrNull
import me.magnum.melonds.R
import me.magnum.melonds.domain.model.ConsoleType
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.impl.layout.SecondaryDisplaySelector
import me.magnum.melonds.profiles.GameColor
import me.magnum.melonds.impl.layout.ThorSettings
import me.magnum.melonds.profiles.TwinUi
import me.magnum.melonds.impl.layout.panel
import me.magnum.melonds.ui.emulator.EmulatorActivity
import me.magnum.melonds.ui.menu.GameData
import me.magnum.melonds.ui.menu.Glass
import me.magnum.melonds.ui.menu.MenuHeader
import me.magnum.melonds.ui.menu.MenuPage
import me.magnum.melonds.ui.menu.MenuPanel
import me.magnum.melonds.ui.menu.PadSteps
import me.magnum.melonds.ui.menu.PageBuilder
import me.magnum.melonds.ui.menu.Press
import me.magnum.melonds.ui.menu.TabbedMenu
import me.magnum.melonds.ui.menu.color
import me.magnum.melonds.ui.menu.title
import java.text.DateFormat

/**
 * The library like a 3DS: the games are on the lower panel, and the upper one shows the chosen game. With one panel there
 * are only the games. The tabs of a game and the page for all games open over them. The activity has the focus all the
 * time and gets all keys.
 */
internal class LibraryPanels(
    private val activity: RomListActivity,
    owner: LifecycleOwner,
    private val stage: FrameLayout,
    private val model: RomListViewModel,
    val data: GameData,
    private val results: LibraryResults,
) : DisplayManager.DisplayListener {
    private val scope = owner.lifecycleScope
    private val displays = activity.getSystemService(DisplayManager::class.java)
    private val back = object : OnBackPressedCallback(false) {
        override fun handleOnBackPressed() = goBack()
    }
    private val hero = Hero(activity)
    private var room = Insets.NONE

    private var games = emptyList<Rom>()
    private var selected: Rom? = null
    private var resumed = false
    private var scanning = false
    private var lower: Presentation? = null
    private var shelf: Shelf? = null
    private var menu: LibraryMenu? = null
    private var more: TabbedMenu? = null
    private var opening: Job? = null
    /** The game that [opening] is for. */
    private var opened: Uri? = null
    /** What came back from another screen before the menu of its game was there again. */
    private val waiting = mutableListOf<Pair<Uri?, LibraryMenu.() -> Unit>>()

    val chosen get() = selected?.uri
    val two get() = lower != null
    val canUseTwoPanels get() = SecondaryDisplaySelector().candidates(activity).isNotEmpty()

    /** Whether the tabs of the chosen game are open. */
    private var inside
        get() = model.libraryInside
        set(value) {
            model.libraryInside = value
            listen()
        }

    init {
        activity.onBackPressedDispatcher.addCallback(owner, back)
        listen()
        scope.launch {
            data.sceneChanges.collect { uri ->
                pictures.remove(uri)
                games.firstOrNull { it.uri == uri }?.let { shelf?.redraw(it) }
                selected?.takeIf { resumed && it.uri == uri }?.let { introduce(it) }
            }
        }
    }

    private fun listen() {
        back.isEnabled = inside || more != null || model.librarySearch.isNotEmpty()
    }

    fun resume() {
        resumed = true
        displays.registerDisplayListener(this, null)
        menu?.reload()
        refresh()
        // A game that has just ended may have left another scene, and the settings may say something else now.
        selected?.let { introduce(it) }
    }

    fun pause() {
        resumed = false
        steps.stop()
        displays.unregisterDisplayListener(this)
        opening?.cancel()
        menu?.let { model.libraryTab = it.tab }
        if (two) {
            dismiss()
            shelf = null
        }
    }

    /** The games are gone. */
    fun close() {
        activity.endSearch()
        closeMenu()
        more?.close()
    }

    fun inset(room: Insets) {
        this.room = room
        hero.inset(room)
        if (!two) shelf?.inset(room)
    }

    override fun onDisplayAdded(displayId: Int) = refresh()
    override fun onDisplayRemoved(displayId: Int) = refresh()
    override fun onDisplayChanged(displayId: Int) = refresh()

    /** The menu has changed how many panels there are to use. */
    fun panelsChanged() = refresh()

    fun redraw() {
        shelf?.redraw()
    }

    fun scanning(now: Boolean) {
        scanning = now
        shelf?.scanning(now)
    }

    fun update(roms: List<Rom>) {
        val first = games.isEmpty()
        games = roms
        val game = roms.firstOrNull { it.uri == model.librarySelection } ?: roms.firstOrNull()
        // The game is gone, and its tabs with it.
        if (inside && selected != null && selected?.uri != game?.uri) leave()
        val other = game != selected
        selected = game
        // A search that finds nothing for a moment does not forget the game.
        if (game != null) model.librarySelection = game.uri
        fillShelf()
        if (first) shelf?.reveal(softly = false)
        refresh()
        if (other) introduce(game)
        if (game != null) menu?.takeIf { it.rom.uri == game.uri }?.update(game)
    }

    private fun fillShelf() = shelf?.run {
        show(games, model.librarySearch, orders[order()])
        scanning(scanning)
    }

    fun select(game: Rom) {
        if (selected?.uri == game.uri) return
        selected = game
        model.librarySelection = game.uri
        shelf?.mark()
        introduce(game, wait = 90)
    }

    /** A finger chooses a game, and the next tap on it starts it. */
    fun tap(game: Rom) = if (selected?.uri == game.uri) play(game) else select(game)

    /** A finger that stays on a game opens its tabs. */
    fun hold(game: Rom) {
        select(game)
        enter()
    }

    fun enter() {
        if (selected == null || !free()) return
        inside = true
        refresh()
    }

    /** Back to the games. */
    fun leave() {
        inside = false
        model.libraryTab = 0
        closeMenu()
        tellKeys()
    }

    private fun goBack() = when {
        inside -> leave()
        more != null -> closeMore()
        else -> findGames("")
    }

    /** Runs [action] in the menu of the chosen game. */
    fun tell(action: LibraryMenu.() -> Unit) {
        val menu = menu
        if (menu == null) waiting.add(model.librarySelection to action) else menu.action()
    }

    private var played = -PAUSE

    /** Starts [game] where it was left, or from [start]. A second tap does not start it twice. */
    fun play(game: Rom, start: Int? = null) {
        val now = SystemClock.elapsedRealtime()
        if (!resumed || now - played < PAUSE || !free()) return
        played = now
        activity.play(game, start)
    }

    fun playChosen() {
        selected?.let { play(it) }
    }

    /** A question on the upper panel does not cover the lower one, but it comes first. Only the search makes way. */
    private fun free() = activity.endSearch() || !two || activity.hasWindowFocus()

    // The chosen game

    /** A picture that was looked for, and the glass that was made of it. There may be none. */
    class Known(val picture: Bitmap?) {
        var glass: Bitmap? = null
    }
    private val pictures = LruCache<Uri, Known>(48)
    fun knownPicture(game: Rom): Known? = pictures[game.uri]
    /** The last scene of [game], as large as a tile needs it. */
    suspend fun picture(game: Rom) = find(game).picture
    private suspend fun find(game: Rom) = pictures[game.uri] ?: Known(data.scene(game, 360)).also { pictures.put(game.uri, it) }
    /** What lies behind the pages of [game] in the dark look. */
    suspend fun glass(game: Rom): Bitmap? = if (!TwinUi(activity).dark) null else with(find(game)) {
        glass ?: picture?.let { Glass.of(it) }?.also { glass = it }
    }

    private var showing: Job? = null
    /** Whether the chosen game goes on somewhere. */
    private var continues = false
    private var about = ""

    /** Shows [game] on the upper panel, and its color everywhere. What a quick pad only passes is not loaded. */
    private fun introduce(game: Rom?, wait: Long = 0) {
        showing?.cancel()
        forgetQuestion()
        if (game == null) {
            continues = false
            about = if (model.librarySearch.isEmpty()) "Your games appear here" else "No game has this name"
            hero.show(activity.getString(R.string.app_name), about, emptyList())
            return hero.picture(null, null, false, GameColor.NONE)
        }
        if (wait > 0) hero.show(game.title, "", emptyList())
        showing = scope.launch {
            delay(wait)
            val left = data.placeLeft(game)
            val icon = data.icon(game)
            val scene = if (two) data.scene(game, 1280) else null
            continues = left != null
            about = when {
                left != null -> "Where you left off: ${time.format(left)}"
                game.lastPlayed != null -> "Last played: ${time.format(game.lastPlayed)}"
                else -> "Not played yet"
            }
            tellKeys()
            hero.picture(scene, icon, data.smoothIcons, icon?.color ?: GameColor.NONE)
            shelf?.introduce(game.title, about, continues, icon?.color ?: GameColor.NONE, glass(game))
        }
    }

    /** The upper panel says what the keys do, unless a page below says it. */
    private fun tellKeys() {
        val game = selected ?: return
        hero.show(game.title, about, if (inside || more != null) emptyList() else listOfNotNull(
            "A" to if (continues) "Continue" else "Play",
            if (continues) "X" to "Start over" else null,
            "L1 R1" to "Settings of the game",
        ))
    }

    private val forget = Runnable { forgetQuestion() }
    private var asked = false

    /** The place where the game was left is lost then, so the first press only asks. */
    private fun startOver(game: Rom) {
        if (!continues) return play(game)
        if (asked) {
            forgetQuestion()
            return play(game, EmulatorActivity.START_OVER)
        }
        asked = true
        ask("Give up this place and start over? Then press X again")
        stage.postDelayed(forget, 5000)
    }

    private fun forgetQuestion() {
        stage.removeCallbacks(forget)
        if (asked) ask(null)
        asked = false
    }

    private fun ask(question: String?) {
        hero.ask(question)
        shelf?.ask(question)
    }

    // The panels

    private fun lowerDisplay(): Display? {
        val settings = ThorSettings(activity)
        val host = ContextCompat.getDisplayOrDefault(activity)
        val peers = SecondaryDisplaySelector().candidates(activity)
        val route = settings.route(host.panel(), peers.map { it.panel() })
        return peers.firstOrNull { settings.enabled && route.hostUpper && it.displayId == route.peer?.id }
    }

    /** Puts everything where it belongs now, if it is not there yet. */
    private fun refresh() {
        if (!resumed) return
        val display = lowerDisplay()
        val moved = shelf == null || lower?.display?.displayId != display?.displayId
        if (moved) {
            dismiss()
            lower = display?.let(::present)
            layOut()
        }
        val game = selected
        val current = menu
        when {
            game == null || !inside -> closeMenu()
            current != null && current.rom.uri == game.uri -> {
                opening?.cancel()
                if (moved) current.mount(panel())
            }
            opening?.isActive != true || opened != game.uri -> open(game)
        }
        if (model.libraryMore && more == null && !inside) openMore() else if (moved) more?.mount(panel())
        if (moved) tellKeys()
    }

    private fun layOut() {
        val lower = lower
        val shelf = Shelf(lower?.context ?: activity, scope, this, two)
        this.shelf = shelf
        stage.removeAllViews()
        if (lower != null) lower.setContentView(shelf.view)
        stage.addView(if (lower != null) hero.view else shelf.view, TwinUi.fill)
        inset(room)
        activity.darkenBars(TwinUi(activity).dark || lower != null)
        fillShelf()
        shelf.reveal(softly = false)
        selected?.let { introduce(it) }
    }

    /** Where a menu goes: over the games on the lower panel, or null for over the activity. The games come back after it. */
    private fun panel() = lower?.let { on ->
        val games = shelf?.view
        MenuPanel(on.context) { view -> if (lower === on) (view ?: games)?.let(on::setContentView) }
    }

    private fun present(display: Display): Presentation? = try {
        Presentation(activity, display).apply {
            requestWindowFeature(Window.FEATURE_NO_TITLE)
            window?.addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE)
            val paper = TwinUi(activity).paper
            window?.setBackgroundDrawable(paper.toDrawable())
            // For a panel with a bar for navigation of its own.
            window?.navigationBarColor = paper
            setOnDismissListener {
                // Android has closed it, for example because the panel has another size now.
                if (lower === this) {
                    lower = null
                    shelf = null
                    stage.post { refresh() }
                }
            }
            show()
        }
    } catch (_: WindowManager.InvalidDisplayException) {
        null
    } catch (_: WindowManager.BadTokenException) {
        null
    } catch (_: SecurityException) {
        null
    }

    private fun dismiss() {
        val old = lower
        lower = null
        old?.dismiss()
    }

    /** Opens the tabs of [game]. Most of what they show is read before that, so that little of it appears late. */
    private fun open(game: Rom) {
        opening?.cancel()
        opened = game.uri
        opening = scope.launch {
            val next = LibraryMenu(this@LibraryPanels, activity, data, results, game, menu?.tab ?: model.libraryTab)
            try {
                withTimeoutOrNull(200) { next.load() }
            } catch (cancel: CancellationException) {
                next.close()
                throw cancel
            }
            menu?.close()
            menu = next
            next.prepare()
            next.mount(panel())
            tellKeys()
            waiting.forEach { (uri, action) -> if (uri == game.uri) next.action() }
            waiting.clear()
        }
    }

    private fun closeMenu() {
        opening?.cancel()
        menu?.close()
        menu = null
    }

    // All games

    private fun order() = model.sorting
    private val orders = listOf("A–Z", "Z–A", "Newest", "Oldest")

    /** Shows the games in another order, from the first one on. */
    private fun sort(order: Int) {
        model.librarySelection = null
        model.sorting = order
        model.roms.value?.let(::update)
        shelf?.reveal(softly = false)
    }

    /** From the names to those that were played last, and back. */
    fun turnOrder() = sort(if (order() < 2) 2 else 0)

    fun lookForGames() = model.refreshRoms()

    /** The button for a search, or the way back from one to all games. */
    fun search() = if (model.librarySearch.isNotEmpty()) findGames("") else activity.askForName(::findGames)

    private fun findGames(name: String) {
        model.librarySearch = name
        listen()
        fillShelf()
    }

    fun openMore() {
        if (more != null || inside || !model.libraryMore && !free()) return
        model.libraryMore = true
        more = TabbedMenu(activity, listOf(MenuPage("All games", R.drawable.menu_system) { allGames() }), {
            val leaf = ContextCompat.getDrawable(activity, R.drawable.ic_twinleaf)?.toBitmap(96, 96)
            MenuHeader(activity.getString(R.string.app_name), listOf(if (games.size == 1) "1 game" else "${games.size} games"), leaf)
        }, "A   Choose       B   Back to the games") { closeMore() }.also {
            it.glass = selected?.let { game -> pictures[game.uri]?.glass }
            it.mount(panel())
        }
        listen()
        tellKeys()
    }

    private fun closeMore() {
        model.libraryMore = false
        more?.close()
        more = null
        listen()
        tellKeys()
    }

    private fun PageBuilder.allGames() {
        action("Settings for all games", "Folders, files of the console, video, sound and buttons", Press("Open", primary = true) { activity.openSettings() })
        choice("Order", "By name, or by the day you played them last", orders, order()) { sort(it) }
        toggle("Dark look", "Like glass over a picture of the game", ui.dark) {
            ui.toggleTheme()
            activity.recreate()
        }
        action("New games", "Looks for them in your folders", Press("Look now") {
            lookForGames()
            closeMore()
        })
        action("Menu of the console", "Starts it without a game. It needs the files of a DS or DSi",
            Press("DS") { activity.launchFirmware(ConsoleType.DS) }, Press("DSi") { activity.launchFirmware(ConsoleType.DSi) })
        action("DSiWare", "Games in the memory of the DSi", Press("Open") { activity.openDsiWare() })
    }

    // The pad

    private val steps = PadSteps { shelf?.step(it) }
    /** Keys whose first press was for the library. What follows from them does not belong to anybody else. */
    private val taken = mutableSetOf<Int>()

    /** Gets every key before Android does. True if it was for the library. */
    fun key(event: KeyEvent): Boolean {
        val code = event.keyCode
        if (event.action == KeyEvent.ACTION_UP) return taken.remove(code)
        if (event.action != KeyEvent.ACTION_DOWN || code == KeyEvent.KEYCODE_VOLUME_UP ||
            code == KeyEvent.KEYCODE_VOLUME_DOWN || code == KeyEvent.KEYCODE_VOLUME_MUTE) return false
        val repeated = event.repeatCount > 0
        val more = more
        when {
            // A key that has opened or closed a page does nothing more until it is pressed again.
            repeated && code in taken && !PadSteps.isStep(code) -> {}
            more != null -> more.onKey(code, repeated)
            inside -> menu?.onKey(code, repeated)
            !onShelf(code, repeated) -> return false
        }
        taken.add(code)
        return true
    }

    private fun onShelf(code: Int, repeated: Boolean): Boolean {
        val game = selected
        when (code) {
            KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_DPAD_RIGHT -> steps.key(code)
            KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_DPAD_CENTER, KeyEvent.KEYCODE_ENTER ->
                if (!repeated && shelf?.press() == false) playChosen()
            KeyEvent.KEYCODE_BUTTON_X -> if (!repeated && game != null) startOver(game)
            KeyEvent.KEYCODE_BUTTON_L1, KeyEvent.KEYCODE_BUTTON_R1 -> if (!repeated) enter()
            KeyEvent.KEYCODE_BUTTON_B -> if (back.isEnabled) goBack() else return false
            else -> return false
        }
        return true
    }

    fun motion(event: MotionEvent): Boolean {
        val more = more
        when {
            more != null -> more.onMotion(event)
            inside -> menu?.onMotion(event)
            else -> steps.motion(event)
        }
        return true
    }

    private companion object {
        const val PAUSE = 1000L
        val time: DateFormat get() = DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.SHORT)
    }
}
