package me.magnum.melonds.ui.menu

import android.app.Activity
import android.content.Context
import android.graphics.Bitmap
import android.graphics.Rect
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.TransitionDrawable
import android.os.Build
import android.text.TextUtils
import android.util.TypedValue
import android.view.Gravity
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.children
import androidx.core.view.isInvisible
import androidx.core.view.isVisible
import androidx.core.widget.TextViewCompat
import me.magnum.melonds.R
import me.magnum.melonds.profiles.TwinUi
import me.magnum.melonds.domain.model.Rect as Area

/** Another panel that the menu can be on. [show] puts a view on it, and null takes that away again. */
internal class MenuPanel(val context: Context, val show: (View?) -> Unit)

/**
 * The menu with a tab for each group of functions. It lies over the lower panel, or over the host if there is
 * only one. Either way the host has the focus and passes on all keys, so the menu moves its own cursor.
 */
internal class TabbedMenu(
    private val activity: Activity,
    private val pages: List<MenuPage>,
    private val header: () -> MenuHeader,
    hint: String,
    /** The page to begin with. */
    start: Int = 0,
    /** What the player has put on the first page. Null if that is not possible. */
    private val pins: Pins? = null,
    /** Moves the picture of the whole host to a part of it, or back with null. */
    private val shrinkPicture: (Area?) -> Unit = {},
    private val leave: () -> Unit,
) {
    private val cover = FrameLayout(activity).apply {
        isClickable = true
        isFocusable = true
        // Without a focused view, Android takes the first press of the cross after a touch for itself.
        isFocusableInTouchMode = true
        // Android would darken everything below, also the game on the other panel.
        if (Build.VERSION.SDK_INT >= 26) defaultFocusHighlightEnabled = false
    }
    private var panel: MenuPanel? = null
    /** Whether the picture of the host should stay in sight, and how both share the host if there is room. */
    private var share = false
    private var split: Split? = null
    /** Whether the picture of the host is beside the menu. */
    val beside get() = split != null
    private var mounted = false
    private lateinit var ui: TwinUi
    private lateinit var root: View
    private lateinit var folder: Folder
    private lateinit var scroll: ScrollView
    private lateinit var side: FrameLayout
    private lateinit var hints: TextView
    private var lines = emptyList<PageBuilder.Line>()
    private var column: ViewGroup? = null
    private val cursor = MenuCursor()
    /** The frame around the cursor's place. A finger does not need it. */
    private var framed = true
    private var pointed: View? = null
    var chosen = start
        private set
    private var width = 0
    private val steps = PadSteps(::step)

    val page get() = pages[chosen]

    /** What the line at the bottom says. */
    var hint = hint
        set(value) {
            field = value
            if (mounted) tellKeys()
        }

    private fun tellKeys() {
        hints.text = ui.keys(if (lines.any { it.pin != null }) "$hint       X   Pin" else hint)
    }

    private val keysAgain = Runnable { if (mounted) tellKeys() }

    /** A setting has come to the first page or has left it. The line at the bottom says so for a moment. */
    private fun tellPin(pin: String) {
        if (!mounted) return
        fill()
        val title = pin.substringAfter('/')
        val first = pages[0].name
        hints.text = if (pins != null && pin in pins) "$title is in the $first tab now" else "$title is not in the $first tab any more"
        hints.removeCallbacks(keysAgain)
        hints.postDelayed(keysAgain, 3000)
    }

    /** What the game shows, for the dark look. It may come a moment later than the menu. */
    var picture: Bitmap? = null
        set(value) {
            field = value
            if (!mounted || !ui.dark || value == null) return
            val fade = TransitionDrawable(arrayOf(Backdrop(ui), Backdrop(ui, value)))
            root.background = fade
            fade.startTransition(180)
        }

    init {
        pins?.told = ::tellPin
        activity.addContentView(cover, TwinUi.fill)
        cover.requestFocus()
        cover.setOnTouchListener { _, event ->
            when (event.actionMasked) {
                MotionEvent.ACTION_DOWN -> look(true)
                MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> look(false)
            }
            false
        }
        // The host can get another size, for example if it is turned.
        cover.addOnLayoutChangeListener { _, _, _, _, _, _, _, _, _ ->
            if (mounted && panel == null && findSplit() != split) cover.post { rebuild() }
        }
    }

    private fun findSplit(): Split? {
        val host = (cover.parent as? View)?.takeIf { share && panel == null } ?: return null
        return Split.of(host.width, host.height, activity.resources.displayMetrics.density)
    }

    /** Builds the whole menu, on [other] or over the host. With [share] it leaves room for the picture of the host. */
    fun mount(other: MenuPanel?, share: Boolean = false) {
        val position = if (::scroll.isInitialized) scroll.scrollY else 0
        panel?.show?.invoke(null)
        panel = other
        this.share = share
        split = findSplit()
        looking = false
        cover.removeAllViews()
        val about = header()
        ui = TwinUi(other?.context ?: activity, about.color)
        root = build(about, other == null)
        when (val split = split) {
            null -> if (other == null) cover.addView(root, TwinUi.fill) else other.show(root)
            else -> {
                cover.addView(root, place(split.menu))
                frame(split)
            }
        }
        shrinkPicture(split?.picture)
        mounted = true
        show(chosen, keep = true)
        // The page is a new one, and only has a height after its first layout.
        scroll.post {
            scroll.scrollTo(0, position)
            if (framed && cursor.row > 0) reveal()
        }
    }

    private fun place(area: Area) =
        FrameLayout.LayoutParams(area.width, area.height).apply { setMargins(area.x, area.y, 0, 0) }

    /** A line around the picture of the host, and what can be done with it. */
    private fun frame(split: Split) = with(ui) {
        val line = dp(1)
        cover.addView(View(context).apply {
            background = GradientDrawable().apply { setStroke(line, 0xff3a4150.toInt()) }
            contentDescription = "Picture of the game"
        }, place(split.picture.run { copy(x = x - line, y = y - line, width = width + 2 * line, height = height + 2 * line) }))
        cover.addView(label("Full size: hold Y, or a finger here", 13, 0xffa7adbd.toInt()).apply {
            gravity = Gravity.CENTER
            setPadding(0, dp(4), 0, 0)
            maxLines = 1
            TextViewCompat.setAutoSizeTextTypeUniformWithConfiguration(this, 9, 13, 1, TypedValue.COMPLEX_UNIT_SP)
        }, place(split.caption))
    }

    private var looking = false

    /** The game in its full size, for as long as a finger or a key is held. */
    private fun look(on: Boolean) {
        val split = split
        if (!mounted || split == null || on == looking) return
        looking = on
        steps.stop()
        cover.children.forEach { it.isInvisible = on }
        shrinkPicture(if (on) null else split.picture)
    }

    /** The key that is held may never be released here. */
    fun letGo() = look(false)

    fun onKeyUp(code: Int) {
        if (code == KeyEvent.KEYCODE_BUTTON_Y) look(false)
    }

    /** Builds everything again, because the bar at the top has changed. */
    fun rebuild() {
        if (mounted) mount(panel, share)
    }

    fun close() {
        mounted = false
        split = null
        shrinkPicture(null)
        steps.stop()
        panel?.show?.invoke(null)
        panel = null
        (cover.parent as? ViewGroup)?.removeView(cover)
    }

    private fun build(about: MenuHeader, onHost: Boolean): View = with(ui) {
        width = split?.run { (menu.width / context.resources.displayMetrics.density).toInt() }
            ?: minOf(context.resources.configuration.screenWidthDp, 1040)
        side = FrameLayout(context)
        scroll = ScrollView(context).apply {
            setPadding(dp(12), 0, dp(12), 0)
            clipToPadding = false
            // The rows end softly below the tabs and above the line at the bottom.
            isVerticalFadingEdgeEnabled = true
            setFadingEdgeLength(dp(14))
            isScrollbarFadingEnabled = false
            scrollBarStyle = View.SCROLLBARS_OUTSIDE_OVERLAY
            scrollBarSize = dp(5)
            if (Build.VERSION.SDK_INT >= 29) verticalScrollbarThumbDrawable = tile(soft and 0x80ffffff.toInt(), radius = 3)
        }
        // Inside of a view, "width" is that of the view.
        val besideWidth = minOf(300, width * 2 / 5)
        val bodyWidth = if (split != null || width < 1040) -1 else dp(width)
        val sheet = row().apply {
            addView(scroll, LinearLayout.LayoutParams(0, -1, 1f))
            addView(side, LinearLayout.LayoutParams(dp(besideWidth), -1))
        }
        val tabs = pages.mapIndexed { index, page ->
            Tab(this, page.name, page.icon).apply { setOnClickListener { show(index) } }
        }
        folder = Folder(this, tabs, sheet)
        hints = label("", 12, soft).apply {
            text = keys(this@TabbedMenu.hint)
            gravity = Gravity.CENTER
            setPadding(0, dp(3), 0, dp(4))
            maxLines = 1
            ellipsize = TextUtils.TruncateAt.END
        }
        val body = column().apply {
            addView(head(about))
            addView(folder, LinearLayout.LayoutParams(-1, 0, 1f))
            addView(hints)
        }
        object : FrameLayout(context) {
            override fun dispatchTouchEvent(event: MotionEvent): Boolean {
                if (event.actionMasked == MotionEvent.ACTION_DOWN) {
                    follow(this, event)
                    framed = false
                    point()
                }
                return super.dispatchTouchEvent(event)
            }
        }.apply {
            isClickable = true
            background = Backdrop(this@with, picture)
            if (onHost) ViewCompat.getRootWindowInsets(activity.window.decorView)
                ?.getInsets(WindowInsetsCompat.Type.displayCutout() or WindowInsetsCompat.Type.systemBars())?.let {
                    // The other sides of a menu beside the picture are not at an edge of the host.
                    val menu = split?.menu
                    setPadding(it.left, if (menu != null && menu.y > 0) 0 else it.top, if (menu != null && menu.y == 0) 0 else it.right, it.bottom)
                }
            addView(body, FrameLayout.LayoutParams(bodyWidth, -1, Gravity.CENTER_HORIZONTAL))
        }
    }

    /** The game's icon and name, and what there is to know about its cartridge. */
    private fun head(about: MenuHeader): View = with(ui) {
        row().apply {
            setPadding(dp(16), dp(10), dp(10), dp(8))
            addView(GameIcon(this@with, 52).apply { show(about.icon) }, LinearLayout.LayoutParams(dp(52), dp(52)))
            addView(column().apply {
                setPadding(dp(13), 0, dp(8), 0)
                addView(label(about.title, 21).apply {
                    typeface = heavy
                    setPadding(0, 0, 0, 0)
                    gravity = Gravity.CENTER_VERTICAL
                    maxLines = 1
                    ellipsize = TextUtils.TruncateAt.END
                    TextViewCompat.setAutoSizeTextTypeUniformWithConfiguration(this, 13, 21, 1, TypedValue.COMPLEX_UNIT_SP)
                }, LinearLayout.LayoutParams(-1, dp(29)))
                addView(label(about.line, 13, if (dark) soft else ink).apply {
                    setPadding(0, 0, 0, 0)
                    if (!dark) alpha = .82f
                    maxLines = 1
                    ellipsize = TextUtils.TruncateAt.END
                    TextViewCompat.setAutoSizeTextTypeUniformWithConfiguration(this, 10, 13, 1, TypedValue.COMPLEX_UNIT_SP)
                    isVisible = text.isNotEmpty()
                }, LinearLayout.LayoutParams(-1, dp(19)))
            }, LinearLayout.LayoutParams(0, -2, 1f))
            addView(ImageView(context).apply {
                setImageDrawable(icon(R.drawable.menu_close, 22, ink))
                scaleType = ImageView.ScaleType.CENTER
                contentDescription = "Close menu"
                background = ripple(GradientDrawable().apply {
                    setColor(0x01000000)
                    cornerRadius = dp(21f)
                })
                setOnClickListener { leave() }
            }, LinearLayout.LayoutParams(dp(42), dp(42)))
        }
    }

    private fun show(index: Int, keep: Boolean = false, onTabs: Boolean = false) {
        chosen = index
        folder.chosen = index
        if (!keep) {
            cursor.start(onTabs)
            lines = emptyList()
        }
        fill()
        if (!keep) scroll.scrollTo(0, 0)
    }

    /** Builds the open page again, because a value on it has changed. */
    fun refresh() {
        if (mounted) fill()
    }

    private fun fill() {
        val builder = PageBuilder(ui, width, ::refresh, page, pins)
        page.fill(builder)
        side.removeAllViews()
        val beside = builder.side
        // Beside the page it stays in view, whatever row the pad is on.
        val fits = width >= 420
        side.isVisible = beside != null && fits
        if (beside != null) {
            if (fits) side.addView(beside, FrameLayout.LayoutParams(-1, -2, Gravity.TOP))
            else builder.column.addView(beside, 0)
        }
        scroll.removeAllViews()
        builder.column.setPadding(0, ui.dp(4), 0, ui.dp(8))
        scroll.addView(builder.column)
        column = builder.column
        // A choice can add rows above its own, or take some away. The pad stays on it.
        val row = cursor.row
        val title = lines.getOrNull(row)?.title
        val name = stop()?.name
        lines = builder.lines
        cursor.fit(lines.map { it.stops.size }, lines.indices.filter { title != null && lines[it].title == title })
        if (name != null) lines.forEachIndexed { index, line ->
            val place = line.stops.indexOfFirst { it.name == name }
            if (place >= 0) cursor.follow(index, place)
        }
        point()
        if (framed && cursor.row != row) scroll.post { if (mounted) reveal() }
        tellKeys()
    }

    /** The pad goes on where the finger was. */
    private fun follow(root: View, event: MotionEvent) {
        val at = IntArray(2)
        root.getLocationInWindow(at)
        val x = event.x.toInt() + at[0]
        val y = event.y.toInt() + at[1]
        lines.forEachIndexed { row, line ->
            line.stops.forEachIndexed { place, stop ->
                val view = if (line.stops.size == 1) line.view else stop.view
                view.getLocationInWindow(at)
                if (Rect(at[0], at[1], at[0] + view.width, at[1] + view.height).contains(x, y)) cursor.go(row, place, places())
            }
        }
    }

    private fun stop() = lines.getOrNull(cursor.row)?.stops?.get(cursor.place)

    private fun point() {
        pointed?.isSelected = false
        pointed = if (!framed) null else if (cursor.row < 0) folder.tabs[chosen] else stop()?.view
        pointed?.isSelected = true
    }

    private fun reveal() {
        if (cursor.row <= 0) return scroll.smoothScrollTo(0, 0)
        val line = lines.getOrNull(cursor.row)?.view ?: return
        line.requestRectangleOnScreen(Rect(0, -ui.dp(10), line.width, line.height + ui.dp(10)), false)
    }

    /** The middle of every place that the pad can reach. */
    private fun places() = lines.map { line ->
        line.stops.map { stop ->
            Rect(0, 0, stop.view.width, stop.view.height).also { column?.offsetDescendantRectToMyCoords(stop.view, it) }.centerX()
        }
    }

    private fun step(code: Int) {
        if (!framed) {
            framed = true
            return point()
        }
        val sideways = when (code) {
            KeyEvent.KEYCODE_DPAD_LEFT -> -1
            KeyEvent.KEYCODE_DPAD_RIGHT -> 1
            else -> 0
        }
        val turn = stop()?.turn
        when {
            sideways == 0 -> cursor.vertical(if (code == KeyEvent.KEYCODE_DPAD_UP) -1 else 1, places())
            cursor.row < 0 -> return show(Math.floorMod(chosen + sideways, pages.size), onTabs = true)
            turn != null -> return turn(sideways)
            else -> cursor.sideways(sideways, places())
        }
        point()
        reveal()
    }

    fun onKey(code: Int, repeated: Boolean) {
        if (code == KeyEvent.KEYCODE_BUTTON_Y && !repeated) return look(true)
        if (looking) return
        when (code) {
            KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_DPAD_RIGHT -> steps.key(code)
            else -> if (!repeated) when (code) {
                KeyEvent.KEYCODE_BUTTON_L1 -> change(-1)
                KeyEvent.KEYCODE_BUTTON_R1 -> change(1)
                KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_DPAD_CENTER, KeyEvent.KEYCODE_ENTER -> {
                    if (!framed) {
                        framed = true
                        point()
                    } else if (cursor.row < 0) {
                        step(KeyEvent.KEYCODE_DPAD_DOWN)
                    } else {
                        stop()?.press?.invoke()
                    }
                }
                KeyEvent.KEYCODE_BUTTON_X -> {
                    if (framed) lines.getOrNull(cursor.row)?.pin?.let { pins?.toggle(it) }
                    framed = true
                    point()
                }
                KeyEvent.KEYCODE_BACK, KeyEvent.KEYCODE_BUTTON_B, KeyEvent.KEYCODE_ESCAPE -> leave()
            }
        }
    }

    private fun change(by: Int) {
        framed = true
        show(Math.floorMod(chosen + by, pages.size))
    }

    fun onMotion(event: MotionEvent) {
        if (looking) return
        val taken = page.stick?.invoke(event.getAxisValue(MotionEvent.AXIS_X), event.getAxisValue(MotionEvent.AXIS_Y)) == true
        steps.motion(event, taken)
    }
}
