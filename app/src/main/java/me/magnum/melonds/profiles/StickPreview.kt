package me.magnum.melonds.profiles

import android.annotation.SuppressLint
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View

/** The touch screen with the circle in which the left stick moves the stylus. */
@SuppressLint("ViewConstructor")
class StickPreview(private val ui: TwinUi, private val profile: () -> GameProfile) : View(ui.context) {
    private val pen = Paint(Paint.ANTI_ALIAS_FLAG)
    private val area = RectF(0f, 0f, 256f, 192f)
    private val shape = Path().apply { addRoundRect(area, 8f, 8f, Path.Direction.CW) }
    private var x = 0f
    private var y = 0f
    /** What the game shows on its touch screen. */
    var picture: Bitmap? = null
        set(value) {
            field = value
            invalidate()
        }
    /** A finger puts the center somewhere else. The last call of a movement has true. */
    var moved: ((Int, Int, Boolean) -> Unit)? = null

    fun stick(x: Float, y: Float) {
        this.x = x
        this.y = y
        invalidate()
    }

    override fun onMeasure(widthSpec: Int, heightSpec: Int) {
        val width = MeasureSpec.getSize(widthSpec)
        setMeasuredDimension(width, resolveSize(width * 192 / 256, heightSpec))
    }

    private val scale get() = minOf(width / 256f, height / 192f)

    override fun onDraw(canvas: Canvas) {
        val profile = profile()
        canvas.translate((width - 256 * scale) / 2, 0f)
        canvas.scale(scale, scale)
        canvas.clipPath(shape)
        pen.style = Paint.Style.FILL
        pen.color = ui.well
        canvas.drawRect(area, pen)
        picture?.let {
            canvas.drawBitmap(it, null, area, null)
            // The circle has to stand out from any picture.
            canvas.drawColor(0x40000000)
        }
        val centerX = profile[Field.centerX].toFloat()
        val centerY = profile[Field.centerY].toFloat()
        val radius = profile[Field.radius].toFloat()
        pen.style = Paint.Style.STROKE
        pen.strokeWidth = 4f
        pen.color = 0x99000000.toInt()
        canvas.drawCircle(centerX, centerY, radius, pen)
        pen.strokeWidth = 2f
        pen.color = 0xffffffff.toInt()
        canvas.drawCircle(centerX, centerY, radius, pen)
        val point = Steering.project(profile, x, y)
        pen.style = Paint.Style.FILL
        canvas.drawCircle(point.x.toFloat(), point.y.toFloat(), 7f, pen)
        pen.color = ui.accent
        canvas.drawCircle(point.x.toFloat(), point.y.toFloat(), 5f, pen)
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        val report = moved ?: return super.onTouchEvent(event)
        if (event.actionMasked == MotionEvent.ACTION_CANCEL) return true
        parent.requestDisallowInterceptTouchEvent(true)
        val left = (width - 256 * scale) / 2
        report(((event.x - left) / scale).toInt().coerceIn(0, 255), (event.y / scale).toInt().coerceIn(0, 191),
            event.actionMasked == MotionEvent.ACTION_UP)
        invalidate()
        return true
    }
}
