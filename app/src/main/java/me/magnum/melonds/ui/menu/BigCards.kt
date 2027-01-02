package me.magnum.melonds.ui.menu

import android.annotation.SuppressLint
import android.graphics.drawable.InsetDrawable
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.LinearLayout
import me.magnum.melonds.R
import me.magnum.melonds.profiles.TwinUi
import java.text.DateFormat
import java.util.Date

/** What a screen of the DS shows. It is as wide as its place and has the shape of that screen. */
@SuppressLint("ViewConstructor")
internal class ScreenPicture(ui: TwinUi, radius: Int = 12) : FrameLayout(ui.context) {
    val image = ImageView(context).apply { scaleType = ImageView.ScaleType.CENTER_CROP }

    init {
        background = ui.tile(0xff22262e.toInt(), radius = radius)
        clipToOutline = true
        addView(image, LayoutParams(-1, -1))
    }

    override fun onMeasure(widthSpec: Int, heightSpec: Int) =
        super.onMeasure(widthSpec, MeasureSpec.makeMeasureSpec(MeasureSpec.getSize(widthSpec) * 3 / 4, MeasureSpec.EXACTLY))
}

/** For a state without a picture, such as one from another device. */
internal fun ImageView.sign(ui: TwinUi) {
    setImageDrawable(ui.icon(R.drawable.menu_states, 40, 0xff7d8493.toInt()))
    scaleType = ImageView.ScaleType.CENTER
}

/** A card of a state, and what the pad can reach on it. */
internal class StateCard(val view: View, val stops: List<Stop>)

/** The picture over the whole card, with the name and the buttons below it. [key] is another one for every card of a page. */
internal fun PageBuilder.stateCard(key: String, picture: View, name: String, note: String, presses: List<Press>): StateCard {
    val words = words(name, note).apply { label.maxLines = 2 }
    val buttons = presses.map { press ->
        button(press, words.ask, name).apply {
            // Four of them have to fit beside each other.
            val side = ui.dp(if (press.label.isEmpty()) 11 else 13)
            setPadding(side, paddingTop, side, paddingBottom)
            if (press.label.isEmpty()) compoundDrawablePadding = 0
            minWidth = ui.dp(40)
        }
    }
    val view = with(ui) {
        column().apply {
            setPadding(dp(9), dp(9), dp(9), dp(9 + TwinUi.SHADE))
            background = sheet()
            addView(picture, LinearLayout.LayoutParams(-1, -2))
            // The buttons of two cards beside each other are at the same height.
            addView(words.view, LinearLayout.LayoutParams(-1, 0, 1f).apply { setMargins(dp(4), dp(8), dp(4), dp(8)) })
            addView(Wrap(ui, gap = 6).apply { buttons.forEach(::addView) }, LinearLayout.LayoutParams(-1, -2))
        }
    }
    return StateCard(view, buttons.zip(presses) { button, press -> Stop(button, name = "$key: ${press.says}") { button.performClick() } })
}

/** Two cards beside each other, or more on a wide panel. */
internal fun PageBuilder.stateCards(cards: List<StateCard>) {
    val columns = if (width < 360) 1 else maxOf(2, width / 250)
    for (group in cards.chunked(columns)) {
        val line = ui.row()
        for (place in 0 until columns) line.addView(group.getOrNull(place)?.view ?: View(ui.context),
            LinearLayout.LayoutParams(0, -1, 1f).apply { setMargins(ui.dp(4), ui.dp(4), ui.dp(4), ui.dp(4)) })
        add(line, group.flatMap { it.stops }, gap = 0)
    }
}

/** A large button for the first page, with a picture or an icon above its name. */
internal fun TwinUi.largeButton(title: String, note: String, icon: Int, picture: View? = null, primary: Boolean = false,
                                on: Boolean = true, action: () -> Unit): View = column().apply {
    val color = if (primary) onAccent else ink
    gravity = Gravity.CENTER_HORIZONTAL
    background = ripple(if (primary) InsetDrawable(raised(true, 18), 0, 0, 0, dp(TwinUi.SHADE)) else sheet(18))
    // A background can bring a padding of its own.
    setPadding(dp(6), dp(11), dp(6), dp(10 + TwinUi.SHADE))
    foreground = ring(18)
    addView(picture ?: ImageView(context).apply {
        setImageDrawable(icon(icon, 32, color))
        scaleType = ImageView.ScaleType.CENTER
    }, LinearLayout.LayoutParams(dp(60), dp(45)))
    addView(label(title, 16, color, true).apply {
        setPadding(0, dp(7), 0, 0)
        maxLines = 1
    }, ViewGroup.LayoutParams(-2, -2))
    addView(label(note, 12, if (primary) onAccent else soft).apply {
        setPadding(0, dp(1), 0, 0)
        gravity = Gravity.CENTER
        setLines(1)
    }, ViewGroup.LayoutParams(-2, -2))
    contentDescription = listOf(title, note).filter { it.isNotEmpty() }.joinToString(", ")
    isEnabled = on
    alpha = if (on) 1f else .5f
    if (on) setOnClickListener { action() }
}

/** How long ago [then] was. The day is enough for anything before yesterday's time. */
internal fun age(then: Date, now: Date = Date()): String {
    val minutes = (now.time - then.time) / 60_000
    return when {
        now.time < then.time - 60_000 || minutes >= 24 * 60 -> DateFormat.getDateInstance(DateFormat.MEDIUM).format(then)
        minutes < 1 -> "Just now"
        minutes < 60 -> "$minutes min ago"
        else -> "${minutes / 60} h ago"
    }
}
