package me.magnum.melonds.ui.emulator

import android.app.Activity
import android.app.Presentation
import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.hardware.display.DisplayManager
import android.os.Bundle
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import android.view.WindowManager
import androidx.core.content.ContextCompat
import me.magnum.melonds.domain.model.Point
import me.magnum.melonds.domain.model.Rect
import me.magnum.melonds.impl.layout.SecondaryDisplaySelector
import me.magnum.melonds.impl.layout.ThorPanels
import me.magnum.melonds.impl.layout.ThorSettings
import me.magnum.melonds.impl.layout.panel
import me.magnum.melonds.ui.emulator.input.Stylus

class PanelTestActivity : Activity(), DisplayManager.DisplayListener {
    private val settings by lazy { ThorSettings(this) }
    private val selector = SecondaryDisplaySelector()
    private lateinit var host: Pattern
    private var peer: Pattern? = null
    private var output: Presentation? = null
    private var identification: ThorIdentification? = null
    private var frame = 0L
    private var swapped = false
    private var running = false
    private val clock = object : Runnable {
        override fun run() {
            if (!running) return
            frame++
            host.invalidate()
            peer?.invalidate()
            host.postOnAnimation(this)
        }
    }

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        host = Pattern(this)
        setContentView(host)
    }

    override fun onStart() {
        super.onStart()
        running = true
        getSystemService(DisplayManager::class.java).registerDisplayListener(this, null)
        refresh()
        host.postOnAnimation(clock)
    }

    override fun onStop() {
        running = false
        getSystemService(DisplayManager::class.java).unregisterDisplayListener(this)
        host.removeCallbacks(clock)
        identification?.dismiss()
        detach()
        super.onStop()
    }

    override fun onDisplayAdded(id: Int) = refresh()
    override fun onDisplayRemoved(id: Int) = refresh()
    override fun onDisplayChanged(id: Int) = refresh()

    private fun detach() {
        host.pen.cancel()
        peer?.pen?.cancel()
        output?.dismiss()
        output = null
        peer = null
        host.upper = null
    }

    private fun refresh(assign: Boolean = false) {
        if (!running || identification != null) return
        val current = ContextCompat.getDisplayOrDefault(this).panel()
        val screens = selector.candidates(this)
        val route = settings.route(current, screens.map { it.panel() })
        if (assign || route.identify) {
            detach()
            identification = ThorIdentification(this, settings) {
                identification = null
                refresh()
            }.also { it.show(current, screens) }
            return
        }
        val target = screens.firstOrNull { it.displayId == route.peer?.id }
        if (target != null && output?.display?.displayId == target.displayId && output?.isShowing == true) return
        detach()
        if (target == null) return
        try {
            val window = Presentation(this, target)
            window.window?.addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE)
            val view = Pattern(window.context)
            window.setContentView(view)
            window.show()
            output = window
            peer = view
            host.upper = route.hostUpper
            view.upper = !route.hostUpper
        } catch (_: WindowManager.InvalidDisplayException) {
            detach()
        } catch (_: WindowManager.BadTokenException) {
            detach()
        } catch (_: SecurityException) {
            detach()
        }
    }

    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean {
        when (keyCode) {
            KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_DPAD_CENTER -> if (event.repeatCount == 0) swap()
            KeyEvent.KEYCODE_BUTTON_X, KeyEvent.KEYCODE_MENU -> if (event.repeatCount == 0) refresh(true)
            else -> return super.onKeyDown(keyCode, event)
        }
        return true
    }

    private fun swap() {
        host.pen.cancel()
        peer?.pen?.cancel()
        swapped = !swapped
    }

    private inner class Pattern(context: Context) : View(context) {
        var upper: Boolean? = null
        private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
        private var contact: Point? = null
        val pen = Stylus { contact = null }

        private fun regions(): Pair<Rect?, Rect?> {
            val pair = ThorPanels.viewports(Rect(0, 0, width, height), upper, settings.integer)
            return if (swapped) pair.second to pair.first else pair
        }

        override fun onTouchEvent(event: MotionEvent): Boolean {
            if (event.actionMasked == MotionEvent.ACTION_DOWN && this === host && event.y < height * .1f) {
                if (event.x < width/2) swap() else refresh(true)
                return true
            }
            val rect = regions().second ?: return false
            when (event.actionMasked) {
                MotionEvent.ACTION_DOWN, MotionEvent.ACTION_MOVE -> {
                    contact = pen.sample(rect, event.x, event.y, event.actionMasked == MotionEvent.ACTION_DOWN)
                    return contact != null
                }
                MotionEvent.ACTION_CANCEL, MotionEvent.ACTION_UP -> pen.cancel()
            }
            return true
        }

        override fun onDraw(canvas: Canvas) {
            canvas.drawColor(Color.BLACK)
            val (top, bottom) = regions()
            fun draw(rect: Rect, touch: Boolean) {
                if (rect.width <= 0) return
                canvas.save()
                canvas.translate(rect.x.toFloat(), rect.y.toFloat())
                canvas.scale(rect.width/256f, rect.height/192f)
                paint.color = if (touch) 0xff074e45.toInt() else 0xff123974.toInt()
                canvas.drawRect(0f, 0f, 256f, 192f, paint)
                paint.color = if (touch) Color.YELLOW else Color.CYAN
                val n = (frame % 176).toFloat()
                if (touch) canvas.drawCircle(128f, n+8, 7f, paint)
                else canvas.drawRect(n, 120f, n+80, 126f, paint)
                paint.textSize = 9f
                paint.color = Color.WHITE
                val role = if (touch) "TOUCH" else "TOP"
                val label = when (upper) { true -> "Upper"; false -> "Lower"; null -> "Stacked" }
                canvas.drawText("$label   /   DS $role   /   #$frame", 9f, 45f, paint)
                paint.textSize = 7f
                canvas.drawText("Host ${host.display?.displayId}   Panel ${display?.displayId}   ${width}x$height   ${display?.refreshRate} Hz", 9f, 61f, paint)
                canvas.drawText("Viewport ${rect.width}x${rect.height} at ${rect.x}, ${rect.y}", 9f, 73f, paint)
                if (touch) contact?.let {
                    canvas.drawLine(0f, it.y.toFloat(), 256f, it.y.toFloat(), paint)
                    canvas.drawLine(it.x.toFloat(), 0f, it.x.toFloat(), 192f, paint)
                    canvas.drawText("${it.x}, ${it.y}", 9f, 89f, paint)
                }
                canvas.restore()
            }
            top?.let { draw(it, false) }
            bottom?.let { draw(it, true) }
            if (this === host) {
                paint.textSize = width/29f
                paint.color = Color.WHITE
                canvas.drawText("A  Swap", width*.08f, height*.07f, paint)
                canvas.drawText("X  Assign", width*.62f, height*.07f, paint)
            }
        }
    }
}
