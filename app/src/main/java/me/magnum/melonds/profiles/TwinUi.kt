package me.magnum.melonds.profiles

import android.content.Context
import android.content.res.ColorStateList
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.ColorDrawable
import android.graphics.drawable.Drawable
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.LayerDrawable
import android.graphics.drawable.RippleDrawable
import android.graphics.drawable.StateListDrawable
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.LinearLayout
import android.widget.TextView
import androidx.core.graphics.drawable.DrawableCompat
import kotlin.math.roundToInt

/** Colors, type and shapes of everything Twinleaf draws itself. */
class TwinUi(val context: Context) {
    private val prefs = context.getSharedPreferences("thor_dual", Context.MODE_PRIVATE)
    val dark = prefs.getBoolean("oled", false)
    val paper = if (dark) 0xff000000.toInt() else 0xffe9ebf0.toInt()
    val card = if (dark) 0xff14171e.toInt() else 0xffffffff.toInt()
    val edge = if (dark) 0xff363c4a.toInt() else 0xffcacedb.toInt()
    val rim = if (dark) 0xff0c0e12.toInt() else 0xfff1f2f6.toInt()
    val line = if (dark) 0xff232833.toInt() else 0xffe6e8ee.toInt()
    /** The groove that a control moves in. */
    val well = if (dark) 0xff282d39.toInt() else 0xffe2e4eb.toInt()
    val ink = if (dark) 0xfff2f4f9.toInt() else 0xff1b1f27.toInt()
    val soft = if (dark) 0xffa7adbd.toInt() else 0xff626877.toInt()
    val blue = if (dark) 0xff7fb0ff.toInt() else 0xff1b5fd0.toInt()
    val red = if (dark) 0xffff8a80.toInt() else 0xffb8352c.toInt()
    val accent = 0xff1c5acb.toInt()
    private val accentTop = 0xff4583e4.toInt()

    val strong: Typeface = Typeface.create("sans-serif-medium", Typeface.BOLD)
    val medium: Typeface = Typeface.create("sans-serif-medium", Typeface.NORMAL)

    fun dp(value: Int) = (value * context.resources.displayMetrics.density).roundToInt()
    fun dp(value: Float) = value * context.resources.displayMetrics.density
    fun toggleTheme() = prefs.edit().putBoolean("oled", !dark).apply()

    fun tile(fill: Int = card, edge: Int = fill, radius: Int = 14) = GradientDrawable().apply {
        setColor(fill)
        cornerRadius = dp(radius).toFloat()
        setStroke(dp(1), edge)
    }

    /** A surface that stands out a little. Blue if it is the main action or the chosen one. */
    fun raised(primary: Boolean = false, radius: Int = 10) = GradientDrawable(
        GradientDrawable.Orientation.TOP_BOTTOM,
        when {
            primary -> intArrayOf(accentTop, accent)
            dark -> intArrayOf(0xff272c38.toInt(), 0xff1c2029.toInt())
            else -> intArrayOf(Color.WHITE, 0xfff3f4f8.toInt())
        }
    ).apply {
        cornerRadius = dp(radius).toFloat()
        setStroke(dp(1), if (primary) 0xff174fb6.toInt() else edge)
    }

    /** The background of the bar at the top. */
    fun bar() = GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
        if (dark) intArrayOf(0xff20242e.toInt(), 0xff14171e.toInt()) else intArrayOf(Color.WHITE, 0xffe3e5ea.toInt())
    ).apply {
        cornerRadius = dp(15f)
        setStroke(dp(1), edge)
    }

    /** For the second press of something that cannot be undone. */
    fun warning(radius: Int = 10) = GradientDrawable(
        GradientDrawable.Orientation.TOP_BOTTOM, intArrayOf(0xffd9534a.toInt(), 0xffb8352c.toInt())
    ).apply { cornerRadius = dp(radius).toFloat() }

    private fun stroke(color: Int, width: Int, radius: Int) = GradientDrawable().apply {
        setColor(Color.TRANSPARENT)
        cornerRadius = dp(radius).toFloat()
        setStroke(dp(width), color)
    }

    /** With a light line that keeps it visible on blue. */
    private fun cursor(radius: Int) =
        LayerDrawable(arrayOf(stroke(if (dark) Color.BLACK else Color.WHITE, 4, radius), stroke(blue, 3, radius)))

    /** Shows where the pad is. It lies over the view. */
    fun ring(radius: Int = 10): Drawable = StateListDrawable().apply {
        for (state in listOf(android.R.attr.state_focused, android.R.attr.state_selected)) {
            addState(intArrayOf(state), cursor(radius))
        }
        addState(intArrayOf(), ColorDrawable(Color.TRANSPARENT))
    }

    /** For one that stays chosen while the pad is elsewhere, which "activated" says. It only keeps a thin line then. */
    fun frame(radius: Int): Drawable = StateListDrawable().apply {
        addState(intArrayOf(android.R.attr.state_focused, -android.R.attr.state_activated), cursor(radius))
        addState(intArrayOf(android.R.attr.state_selected), stroke(blue, 2, radius))
        addState(intArrayOf(), ColorDrawable(Color.TRANSPARENT))
    }

    fun ripple(shape: Drawable): Drawable =
        object : RippleDrawable(ColorStateList.valueOf(if (dark) 0x33ffffff else 0x1f000000), shape, null) {
            // By itself, it also shades a view that has the focus. That has a ring already.
            override fun onStateChange(states: IntArray) =
                super.onStateChange(states.filter { it != android.R.attr.state_focused }.toIntArray())
        }

    fun icon(id: Int, size: Int, color: Int): Drawable =
        DrawableCompat.wrap(requireNotNull(androidx.core.content.ContextCompat.getDrawable(context, id)).mutate()).apply {
            setTint(color)
            setBounds(0, 0, dp(size), dp(size))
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
        if (bold) typeface = strong
        setPadding(dp(6), dp(4), dp(6), dp(4))
    }

    fun button(title: String, primary: Boolean = false, icon: Int = 0, action: () -> Unit) =
        label(title, 15, if (primary) Color.WHITE else ink).apply {
            typeface = medium
            background = ripple(raised(primary))
            foreground = ring()
            gravity = Gravity.CENTER
            if (icon != 0) {
                setCompoundDrawables(icon(icon, 18, currentTextColor), null, null, null)
                compoundDrawablePadding = dp(6)
            }
            minHeight = dp(44)
            minWidth = dp(48)
            setPadding(dp(14), dp(6), dp(14), dp(6))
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

    companion object {
        /** Fills its parent. */
        val fill get() = ViewGroup.LayoutParams(-1, -1)
    }
}
