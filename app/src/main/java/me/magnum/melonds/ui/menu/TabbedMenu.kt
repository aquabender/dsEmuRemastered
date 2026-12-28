package me.magnum.melonds.ui.menu

import android.app.Activity
import android.content.Context
import android.graphics.Rect
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.LayerDrawable
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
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
import androidx.core.graphics.drawable.toDrawable
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.isVisible
import androidx.core.widget.TextViewCompat
import me.magnum.melonds.R
import me.magnum.melonds.profiles.TwinUi
import kotlin.math.abs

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
    /** Takes all touches on the host. Without that the menu can only be on another panel, and the host stays usable. */
    val covers: Boolean = true,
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
    private var mounted = false
    private lateinit var ui: TwinUi
    private lateinit var folder: Folder
    private lateinit var scroll: ScrollView
    private lateinit var side: FrameLayout
    private lateinit var hints: TextView
    private var lines = emptyList<PageBuilder.Line>()
    private var column: ViewGroup? = null
    private val cursor = MenuCursor()
    /** The frame around the cursor's place. A finger does not need it. */
    private var framed = covers
    private var pointed: View? = null
    var chosen = start
        private set
    private var width = 0
    private val timer = Handler(Looper.getMainLooper())

    val page get() = pages[chosen]

    /** Whether the pad is in this menu. As long as it is elsewhere, there is no frame. */
    var entered = covers
        set(value) {
            field = value
            framed = value
            if (mounted) point()
        }

    /** What the line at the bottom says. */
    var hint = hint
        set(value) {
            field = value
            if (mounted) hints.text = value
        }

    init {
        if (covers) {
            activity.addContentView(cover, TwinUi.fill)
            cover.requestFocus()
        }
    }

    /** Builds the whole menu, on [other] or over the host. */
    fun mount(other: MenuPanel?) {
        if (other == null && !covers) return
        val position = if (::scroll.isInitialized) scroll.scrollY else 0
        panel?.show?.invoke(null)
        panel = other
        cover.removeAllViews()
        ui = TwinUi(other?.context ?: activity)
        val root = build(other == null)
        if (other == null) cover.addView(root, TwinUi.fill) else other.show(root)
        mounted = true
        show(chosen, keep = true)
        // The page is a new one, and only has a height after its first layout.
        scroll.post {
            scroll.scrollTo(0, position)
            if (framed && cursor.row > 0) reveal()
        }
    }

    /** Builds everything again, because the bar at the top has changed. */
    fun rebuild() {
        if (mounted) mount(panel)
    }

    fun close() {
        mounted = false
        timer.removeCallbacksAndMessages(null)
        panel?.show?.invoke(null)
        panel = null
        (cover.parent as? ViewGroup)?.removeView(cover)
    }

    private fun build(onHost: Boolean): View = with(ui) {
        width = minOf(context.resources.configuration.screenWidthDp, 1040)
        side = FrameLayout(context)
        scroll = ScrollView(context).apply {
            setPadding(dp(10), dp(8), dp(10), dp(8))
            clipToPadding = false
            isScrollbarFadingEnabled = false
            scrollBarStyle = View.SCROLLBARS_OUTSIDE_OVERLAY
            scrollBarSize = dp(5)
            if (Build.VERSION.SDK_INT >= 29) verticalScrollbarThumbDrawable = tile(soft, soft, 3)
        }
        // Inside of a view, "width" is that of the view.
        val besideWidth = minOf(300, width * 2 / 5)
        val bodyWidth = if (width < 1040) -1 else dp(width)
        val sheet = row().apply {
            background = tile(card, line, 11)
            clipToOutline = true
            addView(scroll, LinearLayout.LayoutParams(0, -1, 1f))
            addView(side, LinearLayout.LayoutParams(dp(besideWidth), -1))
        }
        val tabs = pages.mapIndexed { index, page ->
            Tab(this, page.name, page.icon).apply { setOnClickListener { show(index) } }
        }
        folder = Folder(this, tabs, sheet)
        val about = header()
        hints = label(hint, 12, soft).apply {
            gravity = Gravity.CENTER
            setPadding(0, dp(3), 0, dp(1))
            maxLines = 1
            ellipsize = TextUtils.TruncateAt.END
        }
        val body = column().apply {
            setPadding(dp(8), dp(8), dp(8), dp(4))
            addView(head(about))
            addView(Holes(this@with), LinearLayout.LayoutParams(-1, dp(20)))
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
            background = LayerDrawable(arrayOf(paper.toDrawable(), Glow(this@with, about.icon)))
            if (onHost) ViewCompat.getRootWindowInsets(activity.window.decorView)
                ?.getInsets(WindowInsetsCompat.Type.displayCutout() or WindowInsetsCompat.Type.systemBars())?.let { setPadding(it.left, it.top, it.right, it.bottom) }
            addView(body, FrameLayout.LayoutParams(bodyWidth, -1, Gravity.CENTER_HORIZONTAL))
        }
    }

    /** The bar with the game's icon, name and cartridge. */
    private fun head(about: MenuHeader): View = with(ui) {
        val wide = width >= 560
        val badges = Wrap(this, gap = 4).apply { about.badges.forEach { addView(badge(it)) } }
        row().apply {
            setPadding(dp(8), dp(7), dp(6), dp(7))
            background = bar()
            addView(GameIcon(this@with, 52).apply { show(about.icon) }, LinearLayout.LayoutParams(dp(52), dp(52)))
            addView(column().apply {
                setPadding(dp(12), 0, dp(8), 0)
                addView(label(about.title, 24, blue).apply {
                    typeface = Typeface.create("sans-serif-black", Typeface.ITALIC)
                    // The slanted last letter needs a little room.
                    setPadding(0, 0, dp(6), 0)
                    includeFontPadding = false
                    gravity = Gravity.CENTER_VERTICAL
                    maxLines = 1
                    ellipsize = TextUtils.TruncateAt.END
                    TextViewCompat.setAutoSizeTextTypeUniformWithConfiguration(this, 13, 24, 1, TypedValue.COMPLEX_UNIT_SP)
                }, LinearLayout.LayoutParams(-1, dp(31)))
                addView(row().apply {
                    addView(label(about.maker, 14, soft).apply {
                        setPadding(0, 0, dp(8), 0)
                        maxLines = 1
                        ellipsize = TextUtils.TruncateAt.END
                    }, LinearLayout.LayoutParams(-2, -2, if (wide) 0f else 1f))
                    if (!wide) addView(badges)
                })
            }, LinearLayout.LayoutParams(0, -2, 1f))
            if (wide) addView(column().apply {
                gravity = Gravity.END
                addView(badges, LinearLayout.LayoutParams(-2, -2))
                addView(label(about.detail, 12, soft).apply { setPadding(0, dp(3), dp(4), 0) },
                    LinearLayout.LayoutParams(-2, -2))
            })
            // Without a cover the menu always stays.
            if (covers) addView(ImageView(context).apply {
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
        if (!keep) cursor.start(onTabs)
        fill()
        if (!keep) scroll.scrollTo(0, 0)
    }

    /** Builds the open page again, because a value on it has changed. */
    fun refresh() {
        if (mounted) fill()
    }

    private fun fill() {
        val builder = PageBuilder(ui, width, ::refresh)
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
        scroll.addView(builder.column)
        column = builder.column
        lines = builder.lines
        cursor.fit(lines.map { it.stops.size })
        point()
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

    private var lastCode = 0
    private var lastTime = 0L
    private var lastStick = false

    private fun step(code: Int, stick: Boolean) {
        // Some pads report their cross twice, as keys and as an axis.
        val now = SystemClock.uptimeMillis()
        val twice = code == lastCode && stick != lastStick && now - lastTime < 60
        if (twice) return
        lastCode = code
        lastTime = now
        lastStick = stick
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
        when (code) {
            KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_DPAD_RIGHT ->
                step(code, false)
            else -> if (!repeated) when (code) {
                KeyEvent.KEYCODE_BUTTON_L1 -> change(-1)
                KeyEvent.KEYCODE_BUTTON_R1 -> change(1)
                KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_DPAD_CENTER, KeyEvent.KEYCODE_ENTER -> {
                    if (!framed) {
                        framed = true
                        point()
                    } else if (cursor.row < 0) {
                        step(KeyEvent.KEYCODE_DPAD_DOWN, false)
                    } else {
                        stop()?.press?.invoke()
                    }
                }
                KeyEvent.KEYCODE_BACK, KeyEvent.KEYCODE_BUTTON_B, KeyEvent.KEYCODE_ESCAPE -> leave()
            }
        }
    }

    private fun change(by: Int) {
        framed = true
        show(Math.floorMod(chosen + by, pages.size))
    }

    private var held = 0

    fun onMotion(event: MotionEvent) {
        val stickX = event.getAxisValue(MotionEvent.AXIS_X)
        val stickY = event.getAxisValue(MotionEvent.AXIS_Y)
        val taken = page.stick?.invoke(stickX, stickY) == true
        fun axis(hat: Int, stick: Float) = event.getAxisValue(hat).let { if (it != 0f || taken) it else stick }
        val x = axis(MotionEvent.AXIS_HAT_X, stickX)
        val y = axis(MotionEvent.AXIS_HAT_Y, stickY)
        val code = when {
            maxOf(abs(x), abs(y)) < if (held == 0) .6f else .4f -> 0
            abs(y) >= abs(x) -> if (y < 0) KeyEvent.KEYCODE_DPAD_UP else KeyEvent.KEYCODE_DPAD_DOWN
            else -> if (x < 0) KeyEvent.KEYCODE_DPAD_LEFT else KeyEvent.KEYCODE_DPAD_RIGHT
        }
        if (code == held) return
        held = code
        timer.removeCallbacks(again)
        if (code == 0) return
        step(code, true)
        timer.postDelayed(again, 350)
    }

    private val again = object : Runnable {
        override fun run() {
            step(held, true)
            timer.postDelayed(this, 110)
        }
    }
}
