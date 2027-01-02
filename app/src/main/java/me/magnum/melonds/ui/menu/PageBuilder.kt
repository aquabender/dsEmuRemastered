package me.magnum.melonds.ui.menu

import android.graphics.Color
import android.graphics.drawable.Drawable
import android.view.View
import android.view.ViewGroup
import android.widget.LinearLayout
import android.widget.TextView
import androidx.core.view.isVisible
import me.magnum.melonds.R
import me.magnum.melonds.profiles.TwinUi
import kotlin.math.ceil

/** One tab. [fill] builds its page from the current values, and runs again after every change. */
internal class MenuPage(
    val name: String,
    val icon: Int,
    /** Gets the left stick. The cursor does too, unless this returns true. */
    val stick: ((Float, Float) -> Boolean)? = null,
    /** Whether the player can have its settings on the first page too. */
    val canPin: Boolean = false,
    val fill: PageBuilder.() -> Unit,
)

/** A button. If it has a [question], the first press only asks it and the second one acts. */
internal class Press(
    val label: String,
    val icon: Int = 0,
    val primary: Boolean = false,
    val question: String? = null,
    /** For a screen reader. A button with only an icon needs it. */
    val says: String = label,
    val action: () -> Unit,
)

/** Builds one page. The pad can reach whatever has a stop in [lines]. */
internal class PageBuilder(
    val ui: TwinUi,
    val width: Int,
    private val refresh: () -> Unit,
    private val page: MenuPage? = null,
    private val pins: Pins? = null,
    /** If this is not null, only the settings with these titles are built. */
    private val only: Set<String>? = null,
) {
    /** With a [pin], the player can have the setting on the first page, or take it away from there. */
    class Line(val view: View, val stops: List<Stop>, val title: String? = null, val pin: String? = null)

    /** A title with a note. [write] changes the note. [ask] puts a question in its place, and null brings the note back. */
    class Words(val title: String, val label: TextView, val view: View, val write: (String) -> Unit, val ask: (String?) -> Unit)

    val column = ui.column()
    val lines = mutableListOf<Line>()
    /** Stays in place beside the page. A narrow panel has it above the first row. */
    var side: View? = null
    val wide get() = width >= 560
    /** False if this only builds a few settings of a page, for another one. */
    val whole get() = only == null

    fun add(view: View, stops: List<Stop> = emptyList(), gap: Int = 4) {
        if (!whole) return
        with(ui) { column.place(view, gap = gap) }
        if (stops.isNotEmpty()) lines.add(Line(view, stops))
    }

    private fun row(title: String, note: String?, control: View?, vararg stops: Stop) = row(words(title, note), control, *stops)

    private fun row(words: Words, control: View?, vararg stops: Stop): View {
        val view = SettingRow(ui, words.view, control)
        if (only != null && words.title !in only) return view
        with(ui) { column.place(view, gap = 3) }
        if (stops.isEmpty()) return view
        val pin = if (pins != null && page?.canPin == true) "${page.name}/${words.title}" else null
        if (pins != null && pin != null) {
            if (pin in pins) words.label.apply {
                layoutParams = LinearLayout.LayoutParams(-2, -2)
                setCompoundDrawables(null, null, ui.icon(R.drawable.menu_pin, 15, ui.soft), null)
                compoundDrawablePadding = ui.dp(6)
                contentDescription = "${words.title}, pinned"
            }
            view.setOnLongClickListener {
                pins.toggle(pin)
                true
            }
        }
        lines.add(Line(view, stops.asList(), words.title, pin))
        return view
    }

    /** The pinned settings of [other]. They are the same as over there, and its own page builds them. */
    fun pinned(other: MenuPage) {
        val titles = pins?.of(other.name).orEmpty()
        if (titles.isEmpty()) return
        val few = PageBuilder(ui, width, refresh, other, pins, titles).also(other.fill)
        if (few.lines.isEmpty()) return
        with(ui) { column.place(few.column, gap = 0) }
        lines.addAll(few.lines)
    }

    fun words(title: String, about: String?): Words {
        var note = about
        val below = ui.label(note.orEmpty(), 13, ui.soft).apply {
            setPadding(0, ui.dp(1), 0, 0)
            isVisible = !note.isNullOrEmpty()
        }
        val label = ui.label(title, 16, ui.ink, true).apply { setPadding(0, 0, 0, 0) }
        val view = ui.column().apply {
            addView(label)
            addView(below)
        }
        return Words(title, label, view, { note = it; below.text = it }) { question ->
            below.minHeight = below.height
            below.text = question ?: note
            below.setTextColor(if (question == null) ui.soft else ui.red)
        }
    }

    fun section(title: String) = add(ui.label(title, 13, ui.soft).apply { typeface = ui.medium }, gap = 2)

    fun text(value: String) = add(ui.label(value, 14, ui.soft), gap = 2)

    fun info(title: String, note: String) {
        row(title, note, null)
    }

    /** The picture of a paused game follows a change a moment later. [later] says what the note should be then. */
    fun choice(title: String, note: String?, options: List<String>, selected: Int, later: (() -> String)? = null, pick: (Int) -> Unit) {
        fun choose(index: Int) {
            if (index == selected || index !in options.indices) return
            pick(index)
            refresh()
        }
        val control = Segments(ui, title, options, selected, ::choose)
        val words = words(title, note)
        if (later != null) for (delay in longArrayOf(150, 500, 1500)) words.view.postDelayed({
            if (words.view.isAttachedToWindow) words.write(later())
        }, delay)
        row(words, control, Stop(control, { choose(selected + it) }) { choose((selected + 1) % options.size) })
    }

    fun toggle(title: String, note: String?, on: Boolean, change: (Boolean) -> Unit) {
        val control = Toggle(ui, title, on) {
            change(it)
            refresh()
        }
        // A finger may press anywhere on the row.
        row(title, note, control, Stop(control, { if ((it > 0) != on) control.performClick() }) { control.performClick() })
            .setOnClickListener { control.performClick() }
    }

    /** A slider redraws itself, so that the page stays the same while a finger is on it. */
    fun slider(title: String, note: String?, range: IntRange, step: Int, value: Int, describe: (Int) -> String,
               change: (Int) -> Unit) {
        val control = Slider(ui, title, range, step, value, describe, change)
        row(title, note, control, Stop(control, control::turn) {})
    }

    fun action(title: String, note: String?, vararg presses: Press): Words {
        val words = words(title, note)
        val controls = presses.map { button(it, words.ask, title) }
        val stops = controls.map(::stop).toTypedArray()
        row(words, controls.singleOrNull() ?: Wrap(ui).apply { controls.forEach(::addView) }, *stops)
        return words
    }

    fun buttons(vararg presses: Press) {
        val controls = presses.map { button(it) }
        add(Wrap(ui, center = true).apply { controls.forEach(::addView) }, controls.map(::stop), gap = 8)
    }

    fun stop(view: View) = Stop(view) { view.performClick() }

    /** Takes the last question back. */
    private var forget: (() -> Unit)? = null

    /**
     * [ask] shows the question beside the button, otherwise it is on the button. No button moves or grows for it:
     * the next quick press would land on another one. [of] is what a screen reader says before the name of the button.
     */
    fun button(press: Press, ask: ((String?) -> Unit)? = null, of: String? = null): TextView {
        var asked = press.question == null
        lateinit var view: TextView
        fun show(text: String?, color: Int, back: Drawable) {
            if (ask != null) ask(text) else view.text = text ?: press.label
            view.setTextColor(color)
            view.compoundDrawables[0]?.setTint(color)
            view.background = back
        }
        view = ui.button(press.label, press.primary, press.icon) {
            if (asked) return@button press.action()
            forget?.invoke()
            val color = view.currentTextColor
            val back = view.background
            val late = Runnable { forget?.invoke() }
            asked = true
            show(press.question, Color.WHITE, ui.ripple(ui.warning()))
            forget = {
                forget = null
                asked = false
                view.removeCallbacks(late)
                show(null, color, back)
            }
            // Somebody who walks away does not find a loaded button later.
            view.postDelayed(late, 5000)
        }
        if (press.question != null && ask == null && press.icon == 0) view.minWidth = maxOf(view.minWidth,
            view.paddingLeft + view.paddingRight + ceil(view.paint.measureText(press.question)).toInt())
        view.isFocusable = false
        if (of != null) view.contentDescription = "$of: ${press.says}"
        return view
    }
}

/** Puts its views side by side, and goes on below if they do not fit. */
internal class Wrap(ui: TwinUi, private val center: Boolean = false, gap: Int = 8) : ViewGroup(ui.context) {
    private val gap = ui.dp(gap)
    private var rows = emptyList<List<View>>()

    override fun onMeasure(widthSpec: Int, heightSpec: Int) {
        val limit = if (MeasureSpec.getMode(widthSpec) == MeasureSpec.UNSPECIFIED) Int.MAX_VALUE else MeasureSpec.getSize(widthSpec)
        val free = MeasureSpec.makeMeasureSpec(0, MeasureSpec.UNSPECIFIED)
        val most = MeasureSpec.makeMeasureSpec(limit, if (limit == Int.MAX_VALUE) MeasureSpec.UNSPECIFIED else MeasureSpec.AT_MOST)
        val found = mutableListOf(mutableListOf<View>())
        var x = 0
        for (index in 0 until childCount) {
            val view = getChildAt(index)
            view.measure(most, free)
            if (x > 0 && x + view.measuredWidth > limit) {
                found.add(mutableListOf())
                x = 0
            }
            found.last().add(view)
            x += view.measuredWidth + gap
        }
        rows = found.filter { it.isNotEmpty() }
        val height = rows.sumOf { row -> row.maxOf { it.measuredHeight } } + gap * maxOf(0, rows.size - 1)
        val widest = rows.maxOfOrNull(::width) ?: 0
        setMeasuredDimension(if (MeasureSpec.getMode(widthSpec) == MeasureSpec.EXACTLY) limit else widest,
            maxOf(height, suggestedMinimumHeight))
    }

    private fun width(row: List<View>) = row.sumOf { it.measuredWidth } + gap * (row.size - 1)

    override fun onLayout(changed: Boolean, l: Int, t: Int, r: Int, b: Int) {
        var y = 0
        for (row in rows) {
            var x = if (center) (r - l - width(row)) / 2 else 0
            val height = row.maxOf { it.measuredHeight }
            for (view in row) {
                val top = y + (height - view.measuredHeight) / 2
                view.layout(x, top, x + view.measuredWidth, top + view.measuredHeight)
                x += view.measuredWidth + gap
            }
            y += height + gap
        }
    }
}
