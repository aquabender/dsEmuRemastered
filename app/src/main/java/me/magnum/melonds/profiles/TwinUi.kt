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
import android.os.Build
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.LinearLayout
import android.widget.TextView
import androidx.core.graphics.drawable.DrawableCompat
import java.util.concurrent.ConcurrentHashMap
import kotlin.math.roundToInt

/**
 * Colors, type and shapes of everything Twinleaf draws itself. There are two looks: a light and calm one, and a dark one
 * like glass over a picture of the game. Both take some of their color from [game], see [GameColor].
 */
class TwinUi(val context: Context, val game: Int = GameColor.NONE) {
    private val prefs = context.getSharedPreferences("thor_dual", Context.MODE_PRIVATE)
    val dark = prefs.getBoolean("oled", false)

    /** Behind everything, where there is no picture. */
    val paper = if (dark) 0xff0c0f16.toInt() else 0xfff3f5f9.toInt()
    /** What a row lies on. In the dark look one sees through it. */
    val card = if (dark) 0x1cffffff else 0xffffffff.toInt()
    val edge = if (dark) 0x22ffffff else 0xffdde2ec.toInt()
    /** The groove that a control moves in. */
    val well = if (dark) 0x4d000000 else 0xffeaeef5.toInt()
    /** A button that is not the main one. */
    val key = if (dark) 0x29ffffff else 0xffe6ebf4.toInt()
    val ink = if (dark) 0xffffffff.toInt() else 0xff171a21.toInt()
    val soft = if (dark) 0xffdce0e9.toInt() else 0xff565d6c.toInt()
    /** For text and lines that stand out. */
    val blue = if (dark) GameColor.glow(game) else 0xff1d5fd6.toInt()
    val red = if (dark) 0xffffb6ad.toInt() else 0xffb8352c.toInt()
    /** What is chosen, and the main button. */
    val accent = if (dark) GameColor.fill(game) else 0xff2f6fe4.toInt()
    val onAccent = if (dark) GameColor.on(accent) else Color.WHITE

    val plain = face(600)
    val medium = face(700)
    val strong = face(800)
    val heavy = face(900)

    fun dp(value: Int) = (value * context.resources.displayMetrics.density).roundToInt()
    fun dp(value: Float) = value * context.resources.displayMetrics.density
    fun toggleTheme() = prefs.edit().putBoolean("oled", !dark).apply()

    /** The rounded letters of the menus. Before Android 8 a font cannot change its weight, so the letters of the system stay. */
    private fun face(weight: Int): Typeface = faces.getOrPut(weight) {
        val rounded = if (Build.VERSION.SDK_INT >= 26) runCatching {
            Typeface.Builder(context.assets, "fonts/nunito.ttf").setFontVariationSettings("'wght' $weight").setWeight(weight).build()
        }.getOrNull() else null
        rounded ?: if (weight < 700) Typeface.DEFAULT else Typeface.create("sans-serif-medium", if (weight < 800) Typeface.NORMAL else Typeface.BOLD)
    }

    fun tile(fill: Int = card, edge: Int = fill, radius: Int = 14) = GradientDrawable().apply {
        setColor(fill)
        cornerRadius = dp(radius).toFloat()
        if (edge != fill) setStroke(dp(1), edge)
    }

    /** What a row or a few things that belong together lie on. The lowest [SHADE] of it are only the soft shadow. */
    fun sheet(radius: Int = 18): Drawable {
        val shape = tile(card, if (dark) edge else card, radius)
        val layers = if (dark) arrayOf(shape) else arrayOf(tile(0x0b203050, radius = radius), tile(0x12203050, radius = radius), shape)
        return LayerDrawable(layers).apply {
            if (!dark) {
                setLayerInset(0, 0, dp(3), 0, 0)
                setLayerInset(1, 0, dp(2), 0, dp(1.5f).roundToInt())
            }
            setLayerInset(layers.lastIndex, 0, 0, 0, dp(SHADE))
        }
    }

    /** A button, or something else to press. It has the strong color if it is the main one or the chosen one. */
    fun raised(primary: Boolean = false, radius: Int = 22) = tile(if (primary) accent else key, radius = radius)

    /** For the second press of something that cannot be undone. */
    fun warning(radius: Int = 22) = tile(0xffc43f35.toInt(), radius = radius)

    private fun stroke(color: Int, width: Int, radius: Int) = GradientDrawable().apply {
        setColor(Color.TRANSPARENT)
        cornerRadius = dp(radius).toFloat()
        setStroke(dp(width), color)
    }

    /** With a second line that keeps it visible on the strong color. */
    private fun cursor(radius: Int) =
        LayerDrawable(arrayOf(stroke(if (dark) 0xb0000000.toInt() else Color.WHITE, 4, radius), stroke(if (dark) Color.WHITE else blue, 3, radius)))

    /** Shows where the pad is. It lies over the view. */
    fun ring(radius: Int = 22): Drawable = StateListDrawable().apply {
        for (state in listOf(android.R.attr.state_focused, android.R.attr.state_selected)) {
            addState(intArrayOf(state), cursor(radius))
        }
        addState(intArrayOf(), ColorDrawable(Color.TRANSPARENT))
    }

    /** For one that stays chosen while the pad is elsewhere, which "activated" says. It only keeps a thin line then. */
    fun frame(radius: Int): Drawable = StateListDrawable().apply {
        addState(intArrayOf(android.R.attr.state_selected, -android.R.attr.state_activated), cursor(radius))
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
        typeface = if (bold) strong else plain
        // The rounded letters have enough room of their own.
        includeFontPadding = false
        setPadding(dp(6), dp(4), dp(6), dp(4))
    }

    fun button(title: String, primary: Boolean = false, icon: Int = 0, action: () -> Unit) =
        label(title, 15, if (primary) onAccent else ink).apply {
            typeface = strong
            background = ripple(raised(primary))
            foreground = ring()
            gravity = Gravity.CENTER
            if (icon != 0) {
                setCompoundDrawables(icon(icon, 18, currentTextColor), null, null, null)
                compoundDrawablePadding = dp(6)
            }
            minHeight = dp(42)
            minWidth = dp(48)
            setPadding(dp(16), dp(6), dp(16), dp(6))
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

        /** How much of a [sheet] is below the card itself. */
        const val SHADE = 3
        private val faces = ConcurrentHashMap<Int, Typeface>()
    }
}
