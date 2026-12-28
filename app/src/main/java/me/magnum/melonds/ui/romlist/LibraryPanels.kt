package me.magnum.melonds.ui.romlist

import android.app.Presentation
import android.hardware.display.DisplayManager
import android.net.Uri
import android.os.SystemClock
import android.view.Display
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import android.view.Window
import android.view.WindowManager
import android.widget.TextView
import androidx.activity.ComponentActivity
import androidx.activity.OnBackPressedCallback
import androidx.core.content.ContextCompat
import androidx.core.graphics.drawable.toDrawable
import androidx.core.view.isVisible
import androidx.lifecycle.LifecycleOwner
import androidx.lifecycle.lifecycleScope
import androidx.recyclerview.widget.GridLayoutManager
import androidx.recyclerview.widget.RecyclerView
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.withTimeoutOrNull
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.impl.layout.SecondaryDisplaySelector
import me.magnum.melonds.impl.layout.ThorSettings
import me.magnum.melonds.impl.layout.panel
import me.magnum.melonds.profiles.TwinUi
import me.magnum.melonds.ui.menu.GameData
import me.magnum.melonds.ui.menu.MenuPanel

/**
 * The cards of all games and the tabs of the chosen one. With two panels the tabs are always on the lower one. With one
 * panel they open over the cards. Either way the activity keeps the focus and gets all keys.
 */
internal class LibraryPanels(
    private val activity: ComponentActivity,
    owner: LifecycleOwner,
    private val grid: RecyclerView,
    private val hint: TextView,
    private val model: RomListViewModel,
    private val data: GameData,
    private val results: LibraryResults,
    private val launch: (Rom, Int?) -> Unit,
) : DisplayManager.DisplayListener {
    private val ui = TwinUi(activity)
    private val scope = owner.lifecycleScope
    private val displays = activity.getSystemService(DisplayManager::class.java)
    private val cards = LibraryCards(activity, ui, scope, data, this)
    private val back = object : OnBackPressedCallback(false) {
        override fun handleOnBackPressed() = leave()
    }
    private var games = emptyList<Rom>()
    private var selected: Rom? = null
    private var resumed = false
    private var lower: Presentation? = null
    private var menu: LibraryMenu? = null
    private var opening: Job? = null
    /** The game that [opening] is for, and whether its tabs will cover the cards. */
    private var opened: Pair<Uri, Boolean>? = null
    /** What came back from another screen before the menu of its game was there again. */
    private val waiting = mutableListOf<Pair<Uri?, LibraryMenu.() -> Unit>>()

    val chosen get() = selected?.uri
    val two get() = lower != null
    val canUseTwoPanels get() = SecondaryDisplaySelector().candidates(activity).isNotEmpty()

    /** Whether the pad is in the tabs and not on the cards. */
    var inside
        get() = model.libraryInside
        private set(value) {
            model.libraryInside = value
            back.isEnabled = value
            menu?.let { if (!it.covers) it.entered = value }
            if (value) menu?.prepare()
            cards.mark(grid)
        }

    init {
        back.isEnabled = inside
        activity.onBackPressedDispatcher.addCallback(owner, back)
        grid.layoutManager = LibraryLayout(activity)
        // A card that changes stays the same view then, and keeps the focus.
        grid.itemAnimator = null
        grid.adapter = cards
        grid.setPadding(0, ui.dp(8), 0, ui.dp(8))
        grid.addOnLayoutChangeListener { _, _, _, _, _, _, _, _, _ -> arrange() }
        hint.setTextColor(ui.soft)
        hint.text = "A   Play       L1  R1   Settings of the game"
    }

    /** As many cards side by side as there is room for, but none wider than necessary. */
    private fun arrange() {
        if (grid.width == 0) return
        val layout = grid.layoutManager as GridLayoutManager
        val count = ((grid.width - ui.dp(12)) / ui.dp(170)).coerceIn(2, games.size.coerceIn(2, 7))
        val inset = maxOf(ui.dp(6), (grid.width - count * ui.dp(228)) / 2)
        if (layout.spanCount != count) layout.spanCount = count
        if (grid.paddingLeft != inset) grid.setPadding(inset, grid.paddingTop, inset, grid.paddingBottom)
    }

    fun resume() {
        resumed = true
        greeted = false
        displays.registerDisplayListener(this, null)
        menu?.reload()
        refresh()
        focus()
    }

    fun pause() {
        resumed = false
        displays.unregisterDisplayListener(this)
        opening?.cancel()
        menu?.let { model.libraryTab = it.tab }
        dismiss()
    }

    /** The cards are gone. */
    fun close() = closeMenu()

    /** The window has the focus. The first time after another screen, the pad shows where it is. */
    fun front() {
        if (!resumed || greeted) return
        greeted = true
        focus(pad = hasPad())
    }

    private fun hasPad() = InputDevice.getDeviceIds().any { id ->
        InputDevice.getDevice(id)?.run { !isVirtual && supportsSource(InputDevice.SOURCE_GAMEPAD) } == true
    }

    override fun onDisplayAdded(displayId: Int) = refresh()
    override fun onDisplayRemoved(displayId: Int) = refresh()
    override fun onDisplayChanged(displayId: Int) = refresh()

    /** The menu has changed how many panels there are to use. The tabs stay open wherever they are then. */
    fun panelsChanged() {
        if (two != (lowerDisplay() != null)) inside = true
        refresh()
    }

    fun redraw() = cards.redraw()

    fun update(roms: List<Rom>) {
        games = roms
        cards.show(roms)
        arrange()
        val game = roms.firstOrNull { it.uri == model.librarySelection } ?: roms.firstOrNull()
        // The game is gone, and its tabs with it.
        if (inside && selected != null && selected?.uri != game?.uri) leave()
        if (game == null) {
            selected = null
            refresh()
        } else {
            select(game)
            menu?.takeIf { it.rom.uri == game.uri }?.update(game)
        }
        focus(pad = fresh && hasPad())
    }

    /** Shows the games in their new order, from the first card on. */
    fun begin() {
        model.librarySelection = null
        model.roms.value?.let(::update)
        grid.scrollToPosition(0)
    }

    fun select(game: Rom) {
        val same = selected?.uri == game.uri
        selected = game
        model.librarySelection = game.uri
        if (same) return
        cards.mark(grid)
        // Games that a quick pad only passes do not need their tabs.
        refresh(wait = if (menu != null && two) 160 else 0)
    }

    /** A finger on a card chooses it. With one panel this opens its tabs. */
    fun tap(game: Rom, card: View) {
        if (two) inside = false
        select(game)
        card.requestFocusFromTouch()
        if (!two) enter()
    }

    private fun enter() {
        inside = true
        refresh()
    }

    /** Brings the pad back to the cards. */
    fun leave() {
        inside = false
        if (!two) {
            closeMenu()
            model.libraryTab = 0
        }
        focus(always = true, pad)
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
        if (!resumed || now - played < PAUSE) return
        played = now
        select(game)
        launch(game, start)
    }

    /** The same from the tabs. A question on the upper panel does not cover them if they are on the lower one. */
    fun playFromTabs(game: Rom, start: Int? = null) {
        if (!two || activity.hasWindowFocus()) play(game, start)
    }

    // The panels

    private fun lowerDisplay(): Display? {
        val settings = ThorSettings(activity)
        val host = ContextCompat.getDisplayOrDefault(activity)
        val peers = SecondaryDisplaySelector().candidates(activity)
        val route = settings.route(host.panel(), peers.map { it.panel() })
        return peers.firstOrNull { settings.enabled && route.hostUpper && it.displayId == route.peer?.id }
    }

    /** Puts the tabs of the chosen game where they belong now, if they are not there yet. */
    private fun refresh(wait: Long = 0) {
        if (!resumed) return
        val display = if (selected == null) null else lowerDisplay()
        val moved = lower?.display?.displayId != display?.displayId
        if (moved) {
            dismiss()
            lower = display?.let(::present)
        }
        hint.isVisible = selected != null && !two
        val game = selected
        val current = menu
        when {
            game == null || !two && !inside -> closeMenu()
            current != null && current.rom.uri == game.uri && current.covers != two -> {
                opening?.cancel()
                if (moved) mount(current)
            }
            opening?.isActive != true || opened != game.uri to !two -> open(game, wait)
        }
    }

    private fun present(display: Display): Presentation? = try {
        Presentation(activity, display).apply {
            requestWindowFeature(Window.FEATURE_NO_TITLE)
            window?.addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE)
            window?.setBackgroundDrawable(ui.paper.toDrawable())
            setOnDismissListener {
                // Android has closed it, for example because the panel has another size now.
                if (lower === this) {
                    lower = null
                    grid.post { refresh() }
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
    private fun open(game: Rom, wait: Long) {
        opening?.cancel()
        opened = game.uri to !two
        opening = scope.launch {
            delay(wait)
            val next = LibraryMenu(this@LibraryPanels, activity, data, results, game, menu?.tab ?: model.libraryTab, covers = !two)
            try {
                withTimeoutOrNull(300) { next.load() }
            } catch (cancel: CancellationException) {
                next.close()
                throw cancel
            }
            discard()
            menu = next
            if (two) next.entered = inside
            if (inside) next.prepare()
            mount(next)
            waiting.forEach { (uri, action) -> if (uri == game.uri) next.action() }
            waiting.clear()
        }
    }

    /** The old view stays until the new one is there, so nothing flashes in between. */
    private fun mount(menu: LibraryMenu) = menu.mount(lower?.let { lower ->
        MenuPanel(lower.context) { view -> if (view != null) lower.setContentView(view) }
    })

    private fun closeMenu() {
        opening?.cancel()
        discard()
    }

    /** The pad goes back to the cards before tabs that cover them are gone. Otherwise Android looks for a place for it. */
    private fun discard() {
        val old = menu ?: return
        if (old.covers && (pad || !grid.isInTouchMode)) grid.requestFocusFromTouch()
        old.close()
        menu = null
    }

    /** Until the pad has been on a card for the first time. */
    private var fresh = true
    private var greeted = false

    /** Puts the pad on the chosen card, unless the user has moved it to the bar at the top. A finger needs no ring there. */
    private fun focus(always: Boolean = false, pad: Boolean = false) {
        grid.post {
            val index = games.indexOfFirst { it.uri == chosen }
            // Before there are any cards, Android puts it there by itself.
            val elsewhere = activity.currentFocus != null && !grid.hasFocus() && !always && !fresh
            if (!resumed || index < 0 || !two && inside || elsewhere) return@post
            fresh = false
            grid.scrollToPosition(index)
            grid.post {
                if (resumed && (pad || !grid.isInTouchMode)) {
                    grid.findViewHolderForAdapterPosition(index)?.itemView?.requestFocusFromTouch()
                }
            }
        }
    }

    // The pad

    /** Keys whose first press went to the tabs. What follows from them does not belong to anybody else. */
    private val taken = mutableSetOf<Int>()
    /** Whether the tabs are handling a key right now, and not a finger. */
    private var pad = false

    /** Gets every key before the views do. True if the tabs have it. */
    fun key(event: KeyEvent): Boolean {
        val code = event.keyCode
        if (event.action == KeyEvent.ACTION_UP) return taken.remove(code)
        if (event.action != KeyEvent.ACTION_DOWN || selected == null || code == KeyEvent.KEYCODE_VOLUME_UP ||
            code == KeyEvent.KEYCODE_VOLUME_DOWN || code == KeyEvent.KEYCODE_VOLUME_MUTE) return false
        val first = event.repeatCount == 0
        if (first) taken.remove(code)
        when {
            inside -> {
                taken.add(code)
                pad = true
                menu?.onKey(code, !first)
                pad = false
            }
            code in taken -> {}
            // After a finger, no card has the focus. The chosen one is still marked, and A is about that.
            first && code == KeyEvent.KEYCODE_BUTTON_A && activity.currentFocus.let { it == null || it === grid } -> {
                taken.add(code)
                selected?.let(::play)
            }
            first && (code == KeyEvent.KEYCODE_BUTTON_L1 || code == KeyEvent.KEYCODE_BUTTON_R1) -> {
                taken.add(code)
                enter()
            }
            else -> return false
        }
        return true
    }

    fun motion(event: MotionEvent): Boolean {
        if (!inside || selected == null) return false
        menu?.onMotion(event)
        return true
    }

    private companion object {
        const val PAUSE = 1000L
    }
}
