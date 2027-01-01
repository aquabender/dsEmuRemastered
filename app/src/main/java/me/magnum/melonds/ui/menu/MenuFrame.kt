package me.magnum.melonds.ui.menu

import android.annotation.SuppressLint
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.text.SpannableString
import android.text.style.ForegroundColorSpan
import android.view.View
import android.view.ViewGroup
import android.view.accessibility.AccessibilityNodeInfo
import me.magnum.melonds.profiles.GameColor
import me.magnum.melonds.profiles.TwinUi

/** What the bar at the top says about the game. Empty [facts] are left out. */
internal class MenuHeader(val title: String, val facts: List<String?> = emptyList(), val icon: Bitmap? = null) {
    val line get() = facts.filterNot { it.isNullOrBlank() }.joinToString("  ·  ")
    val color get() = icon?.color ?: GameColor.NONE
}

/** The color of a game with this icon. */
internal val Bitmap.color get() = IntArray(width * height).let {
    getPixels(it, 0, width, 0, 0, width, height)
    GameColor.of(it)
}

/** A line about what the keys do. Their names stand out. */
internal fun TwinUi.keys(text: String) = SpannableString(text).apply {
    for (key in KEYS.findAll(text)) setSpan(ForegroundColorSpan(ink), key.range.first, key.range.last + 1, 0)
}

private val KEYS = Regex("(?:^|(?<= {2}))(?:[LR][123]|[ABXY])(?= {2})")

/** The name and the picture of a page. The open one has both, on a light pill. */
@SuppressLint("ViewConstructor")
internal class Tab(private val ui: TwinUi, private val name: String, icon: Int) : View(ui.context) {
    private val picture = ui.icon(icon, 20, ui.soft)
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        typeface = ui.strong
        textSize = 14.5f * resources.displayMetrics.scaledDensity
    }
    private val gap = ui.dp(7)
    private val color get() = if (!chosen) ui.soft else if (ui.dark) ui.ink else ui.blue
    var chosen = false
        set(value) {
            field = value
            picture.setTint(color)
            background = if (!value) null else if (ui.dark) ui.tile(0x2effffff, ui.edge, 20) else ui.sheet(20)
            invalidate()
        }
    var named = true

    init {
        contentDescription = name
        foreground = ui.ring(20)
        isClickable = true
    }

    override fun onInitializeAccessibilityNodeInfo(info: AccessibilityNodeInfo) {
        super.onInitializeAccessibilityNodeInfo(info)
        info.isSelected = chosen
    }

    fun room(named: Boolean) =
        picture.bounds.width() + if (named) gap + paint.measureText(name).toInt() + ui.dp(30) else ui.dp(16)

    override fun onDraw(canvas: Canvas) {
        val size = picture.bounds.width()
        val middle = (height - if (ui.dark) 0 else ui.dp(TwinUi.SHADE)) / 2f
        val x = (width - size - if (named) gap + paint.measureText(name) else 0f) / 2
        canvas.save()
        canvas.translate(x, middle - size / 2f)
        picture.draw(canvas)
        canvas.restore()
        if (!named) return
        paint.color = color
        canvas.drawText(name, x + size + gap, middle - (paint.ascent() + paint.descent()) / 2, paint)
    }
}

/** The tabs in one line, and the page of the chosen one below them. */
@SuppressLint("ViewConstructor")
internal class Folder(private val ui: TwinUi, val tabs: List<Tab>, private val page: View) : ViewGroup(ui.context) {
    private val bar = ui.dp(48)
    private val margin = ui.dp(10)
    var chosen = 0
        set(value) {
            field = value
            tabs.forEachIndexed { index, tab -> tab.chosen = index == value }
            requestLayout()
        }

    init {
        tabs.forEach(::addView)
        addView(page)
    }

    override fun onMeasure(widthSpec: Int, heightSpec: Int) {
        val width = MeasureSpec.getSize(widthSpec)
        val height = MeasureSpec.getSize(heightSpec)
        val room = width - 2 * margin
        // A narrow panel only has room for the name of the chosen page.
        val all = tabs.sumOf { it.room(true) } <= room
        tabs.forEachIndexed { index, tab -> tab.named = all || index == chosen }
        val wanted = tabs.map { it.room(it.named) }
        val spare = ((room - wanted.sum()) / tabs.size).coerceAtMost(ui.dp(26))
        tabs.forEachIndexed { index, tab -> tab.measure(exactly(wanted[index] + spare), exactly(bar - ui.dp(8))) }
        page.measure(exactly(width), exactly(height - bar))
        setMeasuredDimension(width, height)
    }

    private fun exactly(size: Int) = MeasureSpec.makeMeasureSpec(maxOf(0, size), MeasureSpec.EXACTLY)

    override fun onLayout(changed: Boolean, l: Int, t: Int, r: Int, b: Int) {
        var x = margin
        for (tab in tabs) {
            tab.layout(x, ui.dp(2), x + tab.measuredWidth, ui.dp(2) + tab.measuredHeight)
            x += tab.measuredWidth
        }
        page.layout(0, bar, page.measuredWidth, bar + page.measuredHeight)
    }
}
