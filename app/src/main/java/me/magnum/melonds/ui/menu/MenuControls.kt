package me.magnum.melonds.ui.menu

import android.annotation.SuppressLint
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.accessibility.AccessibilityNodeInfo
import android.widget.SeekBar
import android.widget.Switch
import android.widget.TextView
import androidx.core.view.children
import me.magnum.melonds.profiles.TwinUi
import kotlin.math.roundToInt

/**
 * A place that the pad can reach. [press] is A. [turn] gets -1 for left and 1 for right. Without it the pad moves on.
 * The pad goes along with one that has a [name] when it is somewhere else on the page after a change.
 */
internal class Stop(val view: View, val turn: ((Int) -> Unit)? = null, val name: String? = null, val press: () -> Unit)

/** One choice out of a few, as a pill. The menu draws the page again after a choice. */
@SuppressLint("ViewConstructor")
internal class Segments(private val ui: TwinUi, title: String, options: List<String>, selected: Int, pick: (Int) -> Unit) :
    ViewGroup(ui.context) {
    private val inset = ui.dp(3)

    init {
        background = ui.tile(ui.well, radius = 21)
        foreground = ui.ring(21)
        options.forEachIndexed { index, name ->
            addView(object : TextView(context) {
                override fun onInitializeAccessibilityNodeInfo(info: AccessibilityNodeInfo) {
                    super.onInitializeAccessibilityNodeInfo(info)
                    info.isCheckable = true
                    info.isChecked = index == selected
                }
            }.apply {
                text = name
                contentDescription = "$title: $name"
                // The arrows of the system font are small.
                val arrow = name.length == 1 && name[0] in '\u2190'..'\u21ff'
                textSize = if (arrow) 22f else 14.5f
                includeFontPadding = !arrow
                typeface = ui.strong
                gravity = Gravity.CENTER
                maxLines = 1
                setTextColor(if (index == selected) ui.onAccent else ui.ink)
                if (index == selected) background = ui.raised(true, 18)
                setOnClickListener { if (index != selected) pick(index) }
            })
        }
    }

    override fun onMeasure(widthSpec: Int, heightSpec: Int) {
        val limit = if (MeasureSpec.getMode(widthSpec) == MeasureSpec.UNSPECIFIED) Int.MAX_VALUE
            else MeasureSpec.getSize(widthSpec) - 2 * inset
        val wanted = children.map { (it as TextView).run { paint.measureText(text.toString()) } + ui.dp(26f) }.toList()
        // All choices give up the same share of their room if the row is narrow.
        val share = minOf(1f, limit / wanted.sum())
        val height = MeasureSpec.makeMeasureSpec(ui.dp(36), MeasureSpec.EXACTLY)
        children.forEachIndexed { index, view ->
            view.measure(MeasureSpec.makeMeasureSpec((wanted[index] * share).toInt(), MeasureSpec.EXACTLY), height)
        }
        setMeasuredDimension(children.sumOf { it.measuredWidth } + 2 * inset, ui.dp(36) + 2 * inset)
    }

    override fun onLayout(changed: Boolean, l: Int, t: Int, r: Int, b: Int) {
        var x = inset
        for (view in children) {
            view.layout(x, inset, x + view.measuredWidth, inset + view.measuredHeight)
            x += view.measuredWidth
        }
    }
}

/** On or off. */
@SuppressLint("ViewConstructor")
internal class Toggle(private val ui: TwinUi, title: String, private var on: Boolean, private val change: (Boolean) -> Unit) :
    View(ui.context) {
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG)

    init {
        contentDescription = title
        foreground = ui.ring(17)
        setOnClickListener {
            on = !on
            invalidate()
            change(on)
        }
    }

    override fun onMeasure(widthSpec: Int, heightSpec: Int) = setMeasuredDimension(ui.dp(60), ui.dp(34))

    override fun onDraw(canvas: Canvas) {
        val pad = ui.dp(3f)
        val round = height / 2f - pad
        val track = ui.tile(if (on) ui.accent else if (ui.dark) ui.key else 0xffcdd4e1.toInt(), radius = 14)
        track.setBounds(pad.toInt(), pad.toInt(), width - pad.toInt(), height - pad.toInt())
        track.draw(canvas)
        val x = if (on) width - pad - round else pad + round
        paint.color = if (on) ui.onAccent else Color.WHITE
        canvas.drawCircle(x, height / 2f, round - ui.dp(3f), paint)
    }

    override fun getAccessibilityClassName(): CharSequence = Switch::class.java.name

    override fun onInitializeAccessibilityNodeInfo(info: AccessibilityNodeInfo) {
        super.onInitializeAccessibilityNodeInfo(info)
        info.isCheckable = true
        @Suppress("DEPRECATION")
        info.isChecked = on
    }
}

/** A number, with its value on the left. It reports every step, also while a finger moves it. */
@SuppressLint("ViewConstructor")
internal class Slider(
    private val ui: TwinUi, private val title: String, private val range: IntRange, private val step: Int, private var value: Int,
    private val describe: (Int) -> String, private val change: (Int) -> Unit,
) : View(ui.context) {
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val text = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = ui.ink
        typeface = ui.strong
        textSize = 14.5f * resources.displayMetrics.scaledDensity
        textAlign = Paint.Align.RIGHT
    }
    private val knob = ui.dp(12f)
    private val from get() = ui.dp(68f) + knob
    private val to get() = width - knob - ui.dp(4f)

    init {
        foreground = ui.ring(20)
        isClickable = true
        describeValue()
    }

    private fun describeValue() {
        contentDescription = "$title: ${describe(value)}"
    }

    fun turn(direction: Int) = set(value + direction * step)

    private fun set(wanted: Int) {
        val next = wanted.coerceIn(range)
        if (next == value) return
        value = next
        describeValue()
        invalidate()
        change(next)
    }

    override fun onMeasure(widthSpec: Int, heightSpec: Int) =
        setMeasuredDimension(resolveSize(ui.dp(290), widthSpec), ui.dp(42))

    override fun onDraw(canvas: Canvas) {
        val y = height / 2f
        val part = (value - range.first).toFloat() / (range.last - range.first)
        val x = from + (to - from) * part
        canvas.drawText(describe(value), ui.dp(60f), y - (text.ascent() + text.descent()) / 2, text)
        val half = ui.dp(4f)
        paint.color = if (ui.dark) ui.key else 0xffdbe1ec.toInt()
        canvas.drawRoundRect(from - half, y - half, to + half, y + half, half, half, paint)
        paint.color = ui.accent
        canvas.drawRoundRect(from - half, y - half, x, y + half, half, half, paint)
        canvas.drawCircle(x, y, knob - ui.dp(1f), paint)
        paint.color = if (ui.dark) ui.onAccent else Color.WHITE
        canvas.drawCircle(x, y, knob - ui.dp(4f), paint)
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        when (event.actionMasked) {
            // The page must not scroll away under the finger.
            MotionEvent.ACTION_DOWN -> parent.requestDisallowInterceptTouchEvent(true)
            MotionEvent.ACTION_MOVE, MotionEvent.ACTION_UP -> {}
            else -> return true
        }
        val part = ((event.x - from) / (to - from)).coerceIn(0f, 1f)
        set(range.first + (part * (range.last - range.first) / step).roundToInt() * step)
        return true
    }

    override fun getAccessibilityClassName(): CharSequence = SeekBar::class.java.name

    override fun onInitializeAccessibilityNodeInfo(info: AccessibilityNodeInfo) {
        super.onInitializeAccessibilityNodeInfo(info)
        info.addAction(AccessibilityNodeInfo.AccessibilityAction.ACTION_SCROLL_FORWARD)
        info.addAction(AccessibilityNodeInfo.AccessibilityAction.ACTION_SCROLL_BACKWARD)
    }

    override fun performAccessibilityAction(action: Int, arguments: android.os.Bundle?): Boolean {
        when (action) {
            AccessibilityNodeInfo.ACTION_SCROLL_FORWARD -> turn(1)
            AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD -> turn(-1)
            else -> return super.performAccessibilityAction(action, arguments)
        }
        return true
    }
}

/** A setting on a card of its own. The control is beside the text, or below if there is too little room for both. */
@SuppressLint("ViewConstructor")
internal class SettingRow(private val ui: TwinUi, private val text: View, private val control: View?) : ViewGroup(ui.context) {
    private val side = ui.dp(15)
    private val pad = ui.dp(9)
    private val shade = ui.dp(TwinUi.SHADE)
    private var below = false

    init {
        background = ui.sheet()
        addView(text)
        control?.let { addView(it) }
    }

    override fun onMeasure(widthSpec: Int, heightSpec: Int) {
        val width = MeasureSpec.getSize(widthSpec) - 2 * side
        val free = MeasureSpec.makeMeasureSpec(0, MeasureSpec.UNSPECIFIED)
        control?.measure(MeasureSpec.makeMeasureSpec(width, MeasureSpec.AT_MOST), free)
        val rest = width - (control?.run { measuredWidth + ui.dp(12) } ?: 0)
        below = control != null && rest < ui.dp(150)
        text.measure(MeasureSpec.makeMeasureSpec(if (below) width else rest, MeasureSpec.EXACTLY), free)
        val height = if (below) text.measuredHeight + control!!.measuredHeight + ui.dp(6)
            else maxOf(text.measuredHeight, control?.measuredHeight ?: 0)
        setMeasuredDimension(width + 2 * side, height + 2 * pad + shade)
    }

    override fun onLayout(changed: Boolean, l: Int, t: Int, r: Int, b: Int) {
        val inner = height - 2 * pad - shade
        val textTop = if (below) pad else pad + (inner - text.measuredHeight) / 2
        text.layout(side, textTop, side + text.measuredWidth, textTop + text.measuredHeight)
        control?.let {
            val top = if (below) pad + inner - it.measuredHeight else pad + (inner - it.measuredHeight) / 2
            it.layout(width - side - it.measuredWidth, top, width - side, top + it.measuredHeight)
        }
    }
}
