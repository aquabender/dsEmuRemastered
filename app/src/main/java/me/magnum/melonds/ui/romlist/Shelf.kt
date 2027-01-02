package me.magnum.melonds.ui.romlist

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Bitmap
import android.graphics.drawable.TransitionDrawable
import android.text.TextUtils
import android.view.Gravity
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.ViewGroup
import android.view.ViewTreeObserver
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView
import androidx.core.graphics.Insets
import androidx.core.view.children
import androidx.core.view.doOnAttach
import androidx.core.view.doOnDetach
import androidx.core.view.isVisible
import androidx.recyclerview.widget.DiffUtil
import androidx.recyclerview.widget.GridLayoutManager
import androidx.recyclerview.widget.RecyclerView
import androidx.swiperefreshlayout.widget.SwipeRefreshLayout
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Job
import kotlinx.coroutines.launch
import me.magnum.melonds.R
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.profiles.TwinUi
import me.magnum.melonds.ui.menu.Backdrop
import me.magnum.melonds.ui.menu.keys
import me.magnum.melonds.ui.menu.title
import kotlin.math.abs
import kotlin.math.roundToInt

/**
 * All games as tiles. Above them are the buttons for all games, and below them those for the chosen one. It moves its own
 * cursor, because the panel that it is on may not have the focus.
 */
internal class Shelf(
    context: Context,
    private val scope: CoroutineScope,
    private val library: LibraryPanels,
    /** Whether the upper panel shows the chosen game. Otherwise the line at the bottom is about it. */
    two: Boolean,
) {
    private val ui = TwinUi(context)
    /** The width of the panel in dp. */
    private val room = context.resources.configuration.screenWidthDp
    /** On a large panel alone, the tiles are a little larger. */
    private val columns = ((room - 24) / if (two) 172f else 196f).roundToInt().coerceIn(2, 7)
    private var games = emptyList<Rom>()

    private val heading = ui.label("", 21).apply {
        typeface = ui.heavy
        maxLines = 1
        ellipsize = TextUtils.TruncateAt.END
    }
    private val search = pill(R.drawable.ic_search) { library.search() }
    private val sort = pill(R.drawable.ic_sort) { library.turnOrder() }
    private val more = pill(R.drawable.menu_system) { library.openMore() }
    private val buttons = listOf(search, sort, more)

    private val tiles = Tiles()
    private val layout = GridLayoutManager(context, columns)
    private val grid = RecyclerView(context).apply {
        layoutManager = layout
        adapter = tiles
        // A tile that changes stays the same view.
        itemAnimator = null
        clipToPadding = false
        descendantFocusability = ViewGroup.FOCUS_BLOCK_DESCENDANTS
        isFocusable = false
        setPadding(ui.dp(8), 0, ui.dp(8), ui.dp(4))
        isVerticalFadingEdgeEnabled = true
        setFadingEdgeLength(ui.dp(10))
    }
    private val refresher = SwipeRefreshLayout(context).apply {
        setColorSchemeColors(0xff2f6fe4.toInt())
        setOnRefreshListener { library.lookForGames() }
        addView(grid, TwinUi.fill)
    }
    private val empty = ui.label("", 16, ui.soft).apply {
        gravity = Gravity.CENTER
        isVisible = false
    }

    private val name = ui.label("", 16, bold = true).apply {
        maxLines = 1
        ellipsize = TextUtils.TruncateAt.END
        setPadding(ui.dp(6), 0, ui.dp(6), 0)
    }
    private val about = ui.label("", 13, ui.soft).apply {
        maxLines = 1
        ellipsize = TextUtils.TruncateAt.END
        setPadding(ui.dp(6), 0, ui.dp(6), 0)
    }
    private val word = ui.label("", 15).apply {
        typeface = ui.strong
        compoundDrawablePadding = ui.dp(6)
        setCompoundDrawables(ui.icon(R.drawable.menu_play, 18, 0), null, null, null)
    }
    /** The button around the [word]. It can be wide, and the picture stays beside the word then. */
    private val play = FrameLayout(context).apply {
        minimumWidth = ui.dp(140)
        minimumHeight = ui.dp(42)
        addView(word, FrameLayout.LayoutParams(-2, -2, Gravity.CENTER))
        setOnClickListener { library.playChosen() }
    }
    private val settings = ui.button("Game settings") { library.enter() }
    private val foot = ui.column().apply {
        setPadding(ui.dp(10), ui.dp(2), ui.dp(10), ui.dp(if (two) 8 else 2))
        val words = ui.column()
        words.addView(name)
        words.addView(about)
        val row = ui.row()
        // Two panels have the name on the upper one, and a narrow panel has no room for it beside the buttons.
        val narrow = !two && room < 480
        with(ui) {
            if (narrow) place(words) else if (!two) row.place(words, 1f)
            row.place(play, if (two || narrow) 1.3f else 0f)
            row.place(settings, if (two || narrow) 1f else 0f)
        }
        addView(row)
    }
    private val hints = ui.label("", 12, ui.soft).apply {
        text = ui.keys(HINTS)
        gravity = Gravity.CENTER
        maxLines = 1
        isVisible = !two
        setPadding(0, 0, 0, ui.dp(4))
    }

    val view: ViewGroup = object : FrameLayout(context) {
        override fun dispatchTouchEvent(event: MotionEvent): Boolean {
            if (event.actionMasked == MotionEvent.ACTION_DOWN && above != null) {
                above = null
                mark()
            }
            return super.dispatchTouchEvent(event)
        }
    }.apply {
        background = Backdrop(ui)
        addView(ui.column().apply {
            addView(ui.row().apply {
                setPadding(ui.dp(12), ui.dp(8), ui.dp(8), ui.dp(2))
                addView(heading, LinearLayout.LayoutParams(0, -2, 1f))
                with(ui) { for (button in buttons) place(button, gap = 3) }
            })
            addView(FrameLayout(context).apply {
                addView(refresher, TwinUi.fill)
                addView(empty, FrameLayout.LayoutParams(-2, -2, Gravity.CENTER))
            }, LinearLayout.LayoutParams(-1, 0, 1f))
            addView(foot)
            addView(hints)
        }, TwinUi.fill)
    }

    /** Which of the [buttons] the pad is on. Null means that it is on the tiles. */
    private var above: Int? = null

    /** A round button. A narrow panel has no room for its name. */
    private fun pill(icon: Int, action: () -> Unit) = ui.button("", icon = icon, action = action).apply {
        background = ui.ripple(ui.tile(if (ui.dark) ui.key else 0xa6ffffff.toInt(), radius = 22))
        isFocusable = false
    }

    private fun TextView.name(name: String) {
        contentDescription = name
        val worded = room >= 520
        text = if (worded) name else ""
        compoundDrawablePadding = if (worded) ui.dp(6) else 0
        ui.dp(if (worded) 13 else 15).let { setPadding(it, paddingTop, it, paddingBottom) }
    }

    fun inset(bars: Insets) = view.setPadding(bars.left, bars.top, bars.right, bars.bottom)

    fun show(next: List<Rom>, query: String, order: String) {
        val before = games
        games = next
        DiffUtil.calculateDiff(object : DiffUtil.Callback() {
            override fun getOldListSize() = before.size
            override fun getNewListSize() = next.size
            override fun areItemsTheSame(old: Int, new: Int) = before[old].uri == next[new].uri
            override fun areContentsTheSame(old: Int, new: Int) = before[old] == next[new]
        }).dispatchUpdatesTo(tiles)
        heading.text = if (query.isEmpty()) "Your games" else "“$query”"
        search.name(if (query.isEmpty()) "Search" else "Show all")
        sort.name(order)
        more.name("Settings")
        foot.isVisible = next.isNotEmpty()
        empty.text = if (query.isEmpty()) "No games found" else "No game has this name"
        tellWhetherEmpty()
        if (next.isEmpty()) above = above ?: 0 else if (before.isEmpty()) above = null
        mark()
    }

    fun scanning(now: Boolean) {
        refresher.isRefreshing = now
        tellWhetherEmpty()
    }

    private fun tellWhetherEmpty() {
        empty.isVisible = games.isEmpty() && !refresher.isRefreshing
    }

    /** The last scene of [game] is another one now. Without a game, all tiles are drawn again. */
    fun redraw(game: Rom? = null) = if (game == null) tiles.notifyItemRangeChanged(0, games.size)
        else games.indexOfFirst { it.uri == game.uri }.let { if (it >= 0) tiles.notifyItemChanged(it) }

    private var color = 0
    private var line = ""
    private var glass: Bitmap? = null

    /** Shows what belongs to the chosen game: its name and where it goes on, its color, and in the dark look its [glass]. */
    fun introduce(title: String, about: String, continues: Boolean, color: Int, glass: Bitmap?) {
        name.text = title
        line = about
        ask(null)
        word.text = if (continues) "Continue" else "Play"
        play.contentDescription = word.text
        if (color == this.color && glass === this.glass) return
        this.color = color
        this.glass = glass
        val look = TwinUi(ui.context, color)
        play.background = look.ripple(look.raised(primary = true))
        word.setTextColor(look.onAccent)
        word.compoundDrawables[0]?.setTint(look.onAccent)
        val now = (view.background as? TransitionDrawable)?.getDrawable(1) ?: view.background
        view.background = TransitionDrawable(arrayOf(now, Backdrop(look, glass))).apply { startTransition(160) }
    }

    /** Puts a question in the place of the line about the chosen game. Null brings that back. */
    fun ask(question: String?) {
        about.text = question ?: line
        about.setTextColor(if (question == null) ui.soft else ui.red)
    }

    // The pad

    fun step(code: Int) {
        val at = games.indexOfFirst { it.uri == library.chosen }
        val button = above
        val sideways = if (code == KeyEvent.KEYCODE_DPAD_LEFT) -1 else if (code == KeyEvent.KEYCODE_DPAD_RIGHT) 1 else 0
        when {
            button != null && sideways != 0 -> above = (button + sideways).coerceIn(buttons.indices)
            button != null -> if (code == KeyEvent.KEYCODE_DPAD_DOWN && games.isNotEmpty()) above = null
            at < 0 -> {}
            sideways != 0 -> choose(at + sideways)
            code == KeyEvent.KEYCODE_DPAD_UP -> if (at >= columns) choose(at - columns) else above = nearest(at)
            // The last row may be a short one.
            at / columns < games.lastIndex / columns -> choose(minOf(at + columns, games.lastIndex))
        }
        mark()
    }

    private fun nearest(index: Int): Int {
        val tile = layout.findViewByPosition(index) ?: return 0
        val middle = grid.left + tile.left + tile.width / 2
        return buttons.indices.minBy { abs(buttons[it].left + buttons[it].width / 2 - middle) }
    }

    private fun choose(index: Int) {
        val game = games.getOrNull(index) ?: return
        library.select(game)
        reveal()
    }

    /** Presses the button that the pad is on. False if it is on the tiles. */
    fun press() = above?.let { buttons[it].performClick() } != null

    /** Brings the chosen game into sight, at once or [softly]. */
    fun reveal(softly: Boolean = true) {
        if (softly) {
            outOfSight()?.let(grid::smoothScrollToPosition)
            return
        }
        // Only once the tiles are there, the grid moves no further than it has to. Android forgets what a view wishes during
        // its own layout, so this waits until the next picture is about to be drawn.
        grid.doOnAttach {
            val window = grid.viewTreeObserver
            val moving = object : ViewTreeObserver.OnPreDrawListener {
                override fun onPreDraw(): Boolean {
                    window.removeOnPreDrawListener(this)
                    val index = outOfSight() ?: return true
                    layout.scrollToPosition(index)
                    return false
                }
            }
            window.addOnPreDrawListener(moving)
            // After sleep, the tiles can go on to the other panel before that. The window that they leave must not wait for
            // them, or nothing is ever drawn in it again.
            grid.doOnDetach { if (window.isAlive) window.removeOnPreDrawListener(moving) }
            grid.invalidate()
        }
    }

    /** The place of the chosen game, unless all of its tile is in sight. */
    private fun outOfSight(): Int? {
        val index = games.indexOfFirst { it.uri == library.chosen }
        val tile = layout.findViewByPosition(index)
        return index.takeIf { it >= 0 && (tile == null || tile.top < 0 || tile.bottom > grid.height) }
    }

    /** Shows again which game is the chosen one, and where the pad is. */
    fun mark() {
        grid.children.forEach { (grid.getChildViewHolder(it) as Holder).mark() }
        buttons.forEachIndexed { index, button -> button.isSelected = index == above }
    }

    private inner class Tiles : RecyclerView.Adapter<Holder>() {
        override fun getItemCount() = games.size
        override fun onCreateViewHolder(parent: ViewGroup, type: Int) = Holder(GameTile(ui))
        override fun onBindViewHolder(holder: Holder, position: Int) = holder.show(games[position])
        // A tile that was out of sight for a moment comes back without being filled again.
        override fun onViewAttachedToWindow(holder: Holder) = holder.mark()
        override fun onViewRecycled(holder: Holder) = holder.stop()
    }

    @SuppressLint("ClickableViewAccessibility")
    private inner class Holder(private val tile: GameTile) : RecyclerView.ViewHolder(tile) {
        private var game: Rom? = null
        private var loading: Job? = null

        init {
            tile.layoutParams = GridLayoutManager.LayoutParams(-1, -2).apply { ui.dp(3).let { setMargins(it, ui.dp(2), it, 0) } }
            tile.setOnClickListener { game?.let(library::tap) }
            tile.setOnLongClickListener {
                game?.let(library::hold)
                true
            }
        }

        fun show(next: Rom) {
            val other = game?.uri != next.uri
            game = next
            tile.title(next.title)
            mark()
            loading?.cancel()
            val known = library.knownPicture(next)
            if (other || known != null) tile.show(library.data.knownIcon(next), library.data.smoothIcons, known?.picture)
            if (known == null) loading = scope.launch {
                val picture = library.picture(next)
                tile.show(library.data.icon(next), library.data.smoothIcons, picture)
            }
        }

        fun mark() {
            tile.isSelected = game?.uri == library.chosen
            tile.isActivated = above != null
        }

        fun stop() {
            loading?.cancel()
        }
    }

    private companion object {
        const val HINTS = "A   Play       X   Start over       L1  R1   Settings of the game"
    }
}
