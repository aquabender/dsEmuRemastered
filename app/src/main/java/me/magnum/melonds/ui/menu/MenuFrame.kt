package me.magnum.melonds.ui.menu

import android.annotation.SuppressLint
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.ColorFilter
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.Path
import android.graphics.PixelFormat
import android.graphics.Rect
import android.graphics.Shader
import android.graphics.drawable.Drawable
import android.view.View
import android.view.accessibility.AccessibilityNodeInfo
import android.view.ViewGroup
import me.magnum.melonds.profiles.TwinUi

/** What the bar at the top says about the game. */
internal class MenuHeader(
    val title: String,
    val maker: String = "",
    val badges: List<String> = emptyList(),
    val detail: String = "",
    val icon: Bitmap? = null,
)

/** The name and the picture of a page. */
@SuppressLint("ViewConstructor")
internal class Tab(private val ui: TwinUi, private val name: String, icon: Int) : View(ui.context) {
    private val picture = ui.icon(icon, 19, ui.soft)
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        typeface = ui.medium
        textSize = 14f * resources.displayMetrics.scaledDensity
    }
    private val gap = ui.dp(6)
    var chosen = false
        set(value) {
            field = value
            picture.setTint(if (value) ui.blue else ui.soft)
            invalidate()
        }
    var named = true

    init {
        contentDescription = name
        foreground = ui.ring(12)
        isClickable = true
    }

    override fun onInitializeAccessibilityNodeInfo(info: AccessibilityNodeInfo) {
        super.onInitializeAccessibilityNodeInfo(info)
        info.isSelected = chosen
    }

    fun room(named: Boolean) =
        picture.bounds.width() + ui.dp(18) + if (named) gap + paint.measureText(name).toInt() + 1 else 0

    override fun onDraw(canvas: Canvas) {
        val size = picture.bounds.width()
        val text = if (named) paint.measureText(name) else 0f
        val x = (width - size - if (named) gap + text else 0f) / 2
        canvas.save()
        canvas.translate(x, (height - size) / 2f)
        picture.draw(canvas)
        canvas.restore()
        if (!named) return
        paint.color = if (chosen) ui.ink else ui.soft
        canvas.drawText(name, x + size + gap, (height - paint.ascent() - paint.descent()) / 2, paint)
    }
}

/** The tabs and the page of the chosen one, with one outline around both. */
@SuppressLint("ViewConstructor")
internal class Folder(private val ui: TwinUi, val tabs: List<Tab>, private val page: View) : ViewGroup(ui.context) {
    private val bar = ui.dp(42)
    private val rim = ui.dp(8)
    private val corner = ui.dp(15f)
    private val joint = ui.dp(8f)
    private val margin = (corner + joint).toInt() + ui.dp(1)
    private val outline = Path()
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
    var chosen = 0
        set(value) {
            field = value
            tabs.forEachIndexed { index, tab -> tab.chosen = index == value }
            requestLayout()
            invalidate()
        }

    init {
        setWillNotDraw(false)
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
        tabs.forEachIndexed { index, tab -> tab.measure(exactly(wanted[index] + spare), exactly(bar - ui.dp(3))) }
        page.measure(exactly(width - 2 * rim), exactly(height - bar - 2 * rim))
        setMeasuredDimension(width, height)
    }

    private fun exactly(size: Int) = MeasureSpec.makeMeasureSpec(maxOf(0, size), MeasureSpec.EXACTLY)

    override fun onLayout(changed: Boolean, l: Int, t: Int, r: Int, b: Int) {
        var x = margin
        for (tab in tabs) {
            tab.layout(x, ui.dp(2), x + tab.measuredWidth, ui.dp(2) + tab.measuredHeight)
            x += tab.measuredWidth
        }
        page.layout(rim, bar + rim, rim + page.measuredWidth, bar + rim + page.measuredHeight)
        trace()
    }

    private fun trace() {
        val left = ui.dp(1f)
        val right = width - left
        val top = bar.toFloat()
        val bottom = height - ui.dp(3f)
        val tab = tabs[chosen]
        val from = tab.left.toFloat()
        val to = tab.right.toFloat()
        val high = tab.top.toFloat()
        val round = ui.dp(12f)
        with(outline) {
            rewind()
            moveTo(left + corner, top)
            lineTo(from - joint, top)
            quadTo(from, top, from, top - joint)
            lineTo(from, high + round)
            quadTo(from, high, from + round, high)
            lineTo(to - round, high)
            quadTo(to, high, to, high + round)
            lineTo(to, top - joint)
            quadTo(to, top, to + joint, top)
            lineTo(right - corner, top)
            quadTo(right, top, right, top + corner)
            lineTo(right, bottom - corner)
            quadTo(right, bottom, right - corner, bottom)
            lineTo(left + corner, bottom)
            quadTo(left, bottom, left, bottom - corner)
            lineTo(left, top + corner)
            quadTo(left, top, left + corner, top)
            close()
        }
    }

    override fun onDraw(canvas: Canvas) {
        paint.style = Paint.Style.FILL
        paint.shader = null
        if (!ui.dark) for ((drop, shade) in listOf(3f to 0x0c000000, 1.5f to 0x14000000)) {
            canvas.save()
            canvas.translate(0f, ui.dp(drop))
            paint.color = shade
            canvas.drawPath(outline, paint)
            canvas.restore()
        }
        paint.color = ui.card
        paint.shader = LinearGradient(0f, 0f, 0f, height.toFloat(), ui.card, ui.rim, Shader.TileMode.CLAMP)
        canvas.drawPath(outline, paint)
        paint.shader = null
        paint.style = Paint.Style.STROKE
        paint.strokeWidth = ui.dp(1f)
        paint.color = ui.edge
        canvas.drawPath(outline, paint)
    }
}

/** The colors of the game's icon as a soft light behind the upper part of the menu. */
internal class Glow(private val ui: TwinUi, icon: Bitmap?) : Drawable() {
    private val paint = Paint(Paint.FILTER_BITMAP_FLAG)
    private val area = Rect()
    private val light = icon?.let { source ->
        val colors = IntArray(COLUMNS) { color(source, it) }
        val strength = if (ui.dark) intArrayOf(110, 100, 45, 0) else intArrayOf(150, 130, 60, 0)
        // Only a few pixels. Stretching them over the whole width makes one soft area of them.
        Bitmap.createBitmap(IntArray(COLUMNS * strength.size) {
            colors[it % COLUMNS] and 0xffffff or (strength[it / COLUMNS] shl 24)
        }, COLUMNS, strength.size, Bitmap.Config.ARGB_8888)
    }

    /** The mean of one upright strip of the icon, a little brighter and stronger than it is. */
    private fun color(icon: Bitmap, column: Int): Int {
        val sum = IntArray(3)
        var count = 0
        for (x in column * icon.width / COLUMNS until (column + 1) * icon.width / COLUMNS) for (y in 0 until icon.height) {
            val pixel = icon.getPixel(x, y)
            if (pixel ushr 24 < 128) continue
            for (part in 0..2) sum[part] += pixel shr (16 - 8 * part) and 255
            count++
        }
        if (count == 0) return ui.paper
        val hsv = FloatArray(3)
        Color.RGBToHSV(sum[0] / count, sum[1] / count, sum[2] / count, hsv)
        hsv[1] = minOf(1f, hsv[1] * 1.4f)
        hsv[2] = maxOf(.75f, hsv[2])
        return Color.HSVToColor(hsv)
    }

    override fun draw(canvas: Canvas) {
        area.set(bounds.left, bounds.top, bounds.right, bounds.top + ui.dp(185))
        light?.let { canvas.drawBitmap(it, null, area, paint) }
    }

    override fun setAlpha(alpha: Int) {}
    override fun setColorFilter(filter: ColorFilter?) {}
    @Deprecated("Deprecated in Java")
    override fun getOpacity() = PixelFormat.TRANSLUCENT

    private companion object {
        const val COLUMNS = 6
    }
}

/** Two rows of small holes, like those in front of a loudspeaker. */
@SuppressLint("ViewConstructor")
internal class Holes(private val ui: TwinUi) : View(ui.context) {
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG)

    override fun onDraw(canvas: Canvas) {
        val gap = ui.dp(9f)
        val size = ui.dp(2f)
        for (line in 0 until 2) {
            val y = height / 2f + (line - .5f) * ui.dp(8f)
            var x = ui.dp(14f) + line * gap / 2
            while (x < width - ui.dp(12f)) {
                paint.color = if (ui.dark) 0x30ffffff else 0xb0ffffff.toInt()
                canvas.drawCircle(x, y + ui.dp(.8f), size, paint)
                paint.color = if (ui.dark) 0xc0000000.toInt() else 0x40101828
                canvas.drawCircle(x, y, size, paint)
                x += gap
            }
        }
    }
}
