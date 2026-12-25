package me.magnum.melonds.profiles

import android.content.Context
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.StateListDrawable
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.LinearLayout
import android.widget.TextView
import kotlin.math.roundToInt

class TwinUi(val context: Context) {
    private val prefs = context.getSharedPreferences("thor_dual", Context.MODE_PRIVATE)
    val dark = prefs.getBoolean("oled", false)
    val paper = if (dark) 0xff000000.toInt() else 0xffedf3fa.toInt()
    val card = if (dark) 0xff101b2a.toInt() else 0xffffffff.toInt()
    val ink = if (dark) 0xffeff6ff.toInt() else 0xff102745.toInt()
    val soft = if (dark) 0xffacc2db.toInt() else 0xff526882.toInt()
    val blue = if (dark) 0xff80bbff.toInt() else 0xff1261bd.toInt()
    val accent = 0xff095dbe.toInt()
    fun dp(value: Int) = (value * context.resources.displayMetrics.density).roundToInt()
    fun toggleTheme() = prefs.edit().putBoolean("oled", !dark).apply()

    fun tile(fill: Int = card, edge: Int = fill, radius: Int = 16) = GradientDrawable().apply {
        setColor(fill)
        cornerRadius = dp(radius).toFloat()
        setStroke(dp(2), edge)
    }

    fun focus(primary: Boolean = false) = StateListDrawable().apply {
        val fill = if (primary) accent else card
        val outline = if (primary) 0xff65e4cd.toInt() else blue
        for (state in listOf(android.R.attr.state_focused, android.R.attr.state_selected, android.R.attr.state_pressed)) {
            addState(intArrayOf(state), tile(fill, outline))
        }
        addState(intArrayOf(), tile(fill))
    }

    fun column(pad: Int = 0) = LinearLayout(context).apply {
        orientation = LinearLayout.VERTICAL
        setPadding(dp(pad), dp(pad), dp(pad), dp(pad))
    }

    fun row() = LinearLayout(context).apply { gravity = Gravity.CENTER_VERTICAL }

    fun label(value: String, size: Int = 15, color: Int = ink, bold: Boolean = false) = TextView(context).apply {
        text = value
        textSize = size.toFloat()
        setTextColor(color)
        if (bold) typeface = Typeface.DEFAULT_BOLD
        setPadding(dp(6), dp(4), dp(6), dp(4))
    }

    fun button(title: String, primary: Boolean = false, action: () -> Unit) =
        label(title, 15, if (primary) -1 else blue, true).apply {
            background = focus(primary)
            gravity = Gravity.CENTER
            minHeight = dp(48)
            minWidth = dp(48)
            setPadding(dp(12), dp(6), dp(12), dp(6))
            isFocusable = true
            setOnClickListener { action() }
        }

    fun LinearLayout.place(view: View, weight: Float = 0f, gap: Int = 4) {
        val across = orientation == LinearLayout.HORIZONTAL
        val width = if (across && weight > 0) 0 else if (across) -2 else -1
        val height = if (!across && weight > 0) 0 else -2
        addView(view, LinearLayout.LayoutParams(width, height, weight).apply {
            setMargins(dp(gap), dp(gap), dp(gap), dp(gap))
        })
    }
}
