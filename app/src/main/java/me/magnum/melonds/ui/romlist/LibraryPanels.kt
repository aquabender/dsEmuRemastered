package me.magnum.melonds.ui.romlist

import android.app.Activity
import android.app.Dialog
import android.app.Presentation
import android.hardware.display.DisplayManager
import android.net.Uri
import android.view.Gravity
import android.view.KeyEvent
import android.view.View
import android.view.Window
import android.view.WindowManager
import android.widget.ImageView
import android.widget.ScrollView
import androidx.core.content.ContextCompat
import androidx.core.view.children
import androidx.recyclerview.widget.GridLayoutManager
import androidx.recyclerview.widget.RecyclerView
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import me.magnum.melonds.R
import me.magnum.melonds.domain.model.SaveStateSlot
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.domain.repositories.SaveStatesRepository
import me.magnum.melonds.impl.layout.SecondaryDisplaySelector
import me.magnum.melonds.impl.layout.ThorSettings
import me.magnum.melonds.impl.layout.panel
import me.magnum.melonds.profiles.Field
import me.magnum.melonds.profiles.GameIdentity
import me.magnum.melonds.profiles.ProfileActivity
import me.magnum.melonds.profiles.ProfileStore
import me.magnum.melonds.profiles.TwinUi
import java.text.DateFormat

internal fun Rom.lastPlayedLabel() = lastPlayed?.let {
    "Played " + DateFormat.getDateInstance(DateFormat.MEDIUM).format(it)
} ?: "Never played"

/** The host owns focus even when the actions live on a non-focusable Presentation. */
internal class LibraryPanels(
    private val activity: Activity,
    private val grid: RecyclerView,
    private val scope: CoroutineScope,
    private val model: RomListViewModel,
    private val states: SaveStatesRepository,
    private val profiles: ProfileStore,
    private val play: (Rom) -> Unit,
    private val settings: (Rom) -> Unit,
) : DisplayManager.DisplayListener {
    val ui = TwinUi(activity)
    private val displays = activity.getSystemService(DisplayManager::class.java)
    private var dialog: Dialog? = null
    private var loading: Job? = null
    private var selected: Rom? = null
    private var resumed = false
    private var actions = emptyList<View>()
    private var action = -1
    private var games = emptyList<Rom>()

    init {
        grid.layoutManager = GridLayoutManager(activity, 1)
        grid.setBackgroundColor(ui.paper)
        grid.setPadding(ui.dp(8), ui.dp(10), ui.dp(8), ui.dp(10))
        grid.addOnLayoutChangeListener { _, _, _, _, _, _, _, _, _ -> sizeCards() }
    }

    private fun sizeCards() {
        if (grid.width == 0) return
        val layout = grid.layoutManager as GridLayoutManager
        val count = ((grid.width - ui.dp(16)) / ui.dp(188)).coerceIn(1, games.size.coerceIn(1, 7))
        val inset = maxOf(ui.dp(8), (grid.width - count * ui.dp(228)) / 2)
        if (layout.spanCount != count) layout.spanCount = count
        if (grid.paddingLeft != inset) grid.setPadding(inset, grid.paddingTop, inset, grid.paddingBottom)
    }

    fun resume() {
        resumed = true
        displays.registerDisplayListener(this, null)
        refresh()
        restoreFocus()
    }

    fun pause() {
        resumed = false
        displays.unregisterDisplayListener(this)
        close()
    }

    override fun onDisplayAdded(displayId: Int) = refresh()
    override fun onDisplayRemoved(displayId: Int) = refresh()
    override fun onDisplayChanged(displayId: Int) = refresh()

    fun update(roms: List<Rom>) {
        games = roms
        sizeCards()
        val target = roms.firstOrNull { it.uri == model.librarySelection } ?: roms.firstOrNull()
        if (target == null) {
            selected = null
            close()
        } else {
            select(target, force = true)
            restoreFocus()
        }
    }

    fun selected(uri: Uri) = model.librarySelection == uri

    fun select(game: Rom, force: Boolean = false) {
        if (!force && selected?.uri == game.uri) return
        selected = game
        model.librarySelection = game.uri
        grid.children.forEach { it.isSelected = it.tag == game.uri }
        action = -1
        if (dialog == null) refresh() else render(game)
    }

    private fun restoreFocus() {
        if (!resumed || games.isEmpty()) return
        grid.post {
            if (!resumed || (!grid.hasFocus() && activity.currentFocus != null)) return@post
            val index = games.indexOfFirst { selected(it.uri) }
            if (index < 0) return@post
            grid.scrollToPosition(index)
            grid.post {
                if (resumed && !grid.isInTouchMode && (grid.hasFocus() || activity.currentFocus == null)) {
                    grid.findViewHolderForAdapterPosition(index)?.itemView?.requestFocus()
                }
            }
        }
    }

    private fun close() {
        loading?.cancel()
        actions = emptyList()
        action = -1
        val old = dialog
        dialog = null
        old?.dismiss()
    }

    private fun refresh() {
        val game = selected ?: return
        if (!resumed || (dialog != null && dialog !is Presentation)) return
        val prefs = ThorSettings(activity)
        val host = ContextCompat.getDisplayOrDefault(activity)
        val peers = SecondaryDisplaySelector().candidates(activity)
        val route = prefs.route(host.panel(), peers.map { it.panel() })
        val lower = peers.firstOrNull { prefs.enabled && route.hostUpper && it.displayId == route.peer?.id }
        if ((dialog as? Presentation)?.display?.displayId == lower?.displayId) return
        close()
        if (lower != null) {
            show(Presentation(activity, lower), game)
        }
    }

    fun details(game: Rom) {
        select(game)
        if (dialog == null) show(Dialog(activity), game)
        highlight(0)
    }

    private fun show(target: Dialog, game: Rom) {
        target.requestWindowFeature(Window.FEATURE_NO_TITLE)
        if (target is Presentation) {
            target.window?.addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE)
        } else {
            target.setOnKeyListener { _, _, event -> key(event) }
        }
        target.setOnDismissListener {
            if (dialog === target) {
                dialog = null
                close()
            }
        }
        dialog = target
        try {
            target.show()
            render(game)
        } catch (_: WindowManager.InvalidDisplayException) {
            close()
        } catch (_: WindowManager.BadTokenException) {
            close()
        } catch (_: SecurityException) {
            close()
        }
    }

    private fun runAction(block: () -> Unit) {
        if (!resumed || !activity.hasWindowFocus() && dialog is Presentation) return
        if (dialog !is Presentation) close()
        block()
    }

    private fun render(game: Rom) {
        val target = dialog ?: return
        loading?.cancel()
        with(TwinUi(target.context)) {
            val title = game.config.customName ?: game.name
            val icon = ImageView(context)
            val slots = label("Checking save states…", 14, soft)
            val profile = label("Checking profile…", 14, soft)
            var identity: GameIdentity? = null
            val launch = button("Play", true) { runAction { play(game) } }
            val edit = button("Profile") {
                identity?.let { runAction { activity.startActivity(ProfileActivity.intent(activity, it, title)) } }
            }.apply { isEnabled = false; alpha = .45f }
            val options = button("Settings") { runAction { settings(game) } }
            actions = listOf(launch, edit, options)
            val content = column(18).apply {
                gravity = Gravity.CENTER_VERTICAL
                place(row().apply {
                    addView(icon, dp(82), dp(82))
                    place(column().apply {
                        place(label(title, 21, ink, true), gap = 0)
                        place(label(game.fileName, 13, soft), gap = 0)
                        place(label(game.lastPlayedLabel(), 13, soft), gap = 0)
                    }, 1f)
                })
                place(row().apply {
                    actions.forEach { place(it, 1f, 3) }
                }, gap = 0)
                place(column(7).apply {
                    background = tile()
                    place(slots, gap = 0)
                    place(profile, gap = 0)
                })
                place(label("L / R   Switch section     ·     A   Select     ·     B   Back", 12, soft).apply {
                    gravity = Gravity.CENTER
                })
            }
            target.setContentView(ScrollView(context).apply {
                setBackgroundColor(paper)
                isFillViewport = true
                addView(content)
            })
            highlight(action)
            loading = scope.launch {
                delay(160) // Skip files crossed during a quick D-pad scroll.
                launch {
                    val bitmap = runCatching { model.getRomIcon(game).bitmap }.getOrNull()
                    if (bitmap == null) icon.setImageResource(R.drawable.ic_twinleaf) else icon.setImageBitmap(bitmap)
                }
                launch {
                    slots.text = withContext(Dispatchers.IO) {
                        runCatching {
                            val saved = states.getRomSaveStates(game).filter { it.exists }.associateBy { it.slot }
                            val names = (1..8).filter(saved::containsKey).map(Int::toString).toMutableList()
                            if (SaveStateSlot.QUICK_SAVE_SLOT in saved) names.add("Quick")
                            val left = saved[SaveStateSlot.LEFT_OFF_SLOT]?.lastUsedDate?.let {
                                "Left off   " + DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.SHORT).format(it)
                            }
                            listOfNotNull(left, if (names.isEmpty()) "No save states" else "Save slots   " + names.joinToString("  ·  "))
                                .joinToString("\n")
                        }.getOrDefault("Save states unavailable")
                    }
                }
                try {
                    val found = profiles.identify(activity, game)
                    val current = profiles.read(activity, found.key)
                    identity = found
                    edit.isEnabled = true
                    edit.alpha = 1f
                    profile.text = if (current == null) "Profile   ·   Global defaults" else {
                        val layout = Field.layout.describe(current[Field.layout])
                        val stick = Field.steering.describe(current[Field.steering])
                        "Profile   ·   $layout   ·   $stick"
                    }
                } catch (e: CancellationException) {
                    throw e
                } catch (_: Exception) {
                    profile.text = "Profile unavailable for this file"
                }
            }
        }
    }

    private fun highlight(index: Int) {
        action = if (index in actions.indices) index else -1
        actions.forEachIndexed { i, item -> item.isSelected = i == action }
    }

    fun key(event: KeyEvent): Boolean {
        val game = selected ?: return false
        if (!resumed || (dialog is Presentation && !activity.hasWindowFocus())) return false
        val code = event.keyCode
        val shoulder = code == KeyEvent.KEYCODE_BUTTON_R1 || code == KeyEvent.KEYCODE_BUTTON_L1
        if (action < 0 && !shoulder) return false
        if (event.action != KeyEvent.ACTION_DOWN || event.repeatCount > 0) return true
        when (code) {
            KeyEvent.KEYCODE_BUTTON_B, KeyEvent.KEYCODE_BACK -> {
                if (dialog !is Presentation) close() else highlight(-1)
            }
            KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_DPAD_CENTER, KeyEvent.KEYCODE_ENTER ->
                actions.getOrNull(action)?.takeIf { it.isEnabled }?.performClick()
            KeyEvent.KEYCODE_BUTTON_R1, KeyEvent.KEYCODE_BUTTON_L1 -> {
                if (action < 0) {
                    // Leave touch mode here so the next D-pad event reaches the actions.
                    grid.children.firstOrNull { it.tag == game.uri }?.requestFocusFromTouch()
                    details(game)
                } else if (dialog !is Presentation) close() else highlight(-1)
            }
            KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_DPAD_UP -> highlight((action - 1).coerceAtLeast(0))
            KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.KEYCODE_DPAD_DOWN -> highlight((action + 1).coerceAtMost(actions.lastIndex))
            else -> return false
        }
        return true
    }
}
