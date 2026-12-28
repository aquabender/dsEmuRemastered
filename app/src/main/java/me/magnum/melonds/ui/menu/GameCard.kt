package me.magnum.melonds.ui.menu

import android.annotation.SuppressLint
import android.graphics.Bitmap
import android.graphics.Color
import android.graphics.Outline
import android.graphics.drawable.BitmapDrawable
import android.graphics.drawable.Drawable
import android.text.TextUtils
import android.view.Gravity
import android.view.View
import android.view.ViewOutlineProvider
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.Space
import android.widget.TextView
import androidx.core.graphics.scale
import androidx.core.view.isVisible
import me.magnum.melonds.R
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.profiles.CartInfo
import me.magnum.melonds.profiles.TwinUi

/** The name that the user has given to a game, or else its own. */
internal val Rom.title get() = config.customName ?: name

/** Many games start with the name of their series. The colon stays with it. */
internal fun splitTitle(title: String): Pair<String, String> {
    val colon = title.indexOf(": ")
    return if (colon <= 0) "" to title else title.substring(0, colon + 1) to title.substring(colon + 2)
}

/** A small gray label, for example with the region of a game. */
internal fun TwinUi.badge(value: String) = label(value, 12, ink).apply {
    background = tile(well, well, 9)
    setPadding(dp(8), dp(2), dp(8), dp(2))
    maxLines = 1
    ellipsize = TextUtils.TruncateAt.END
}

/** The icon of a game on a light tile. Its 32 pixels stay square. */
@SuppressLint("ViewConstructor", "AppCompatCustomView")
internal class GameIcon(private val ui: TwinUi, private val size: Int) : ImageView(ui.context) {
    init {
        background = ui.tile(if (ui.dark) 0xff1d212b.toInt() else Color.WHITE, ui.edge, size / 4)
        scaleType = ScaleType.CENTER
        clipToOutline = true
        outlineProvider = object : ViewOutlineProvider() {
            override fun getOutline(view: View, outline: Outline) =
                outline.setRoundRect(0, 0, view.width, view.height, ui.dp(size / 4f))
        }
        show(null)
    }

    fun show(icon: Bitmap?, smooth: Boolean = false) = setImageDrawable(if (icon == null) {
        ui.icon(R.drawable.menu_games, size / 2, ui.soft)
    } else {
        val pixels = maxOf(1, ui.dp(size - 8) / icon.width) * icon.width
        BitmapDrawable(resources, icon.scale(pixels, pixels, smooth))
    })
}

/** A game with what is on its cartridge, and the [button] to play it. The [frame] shows where the pad is. */
@SuppressLint("ViewConstructor")
internal class GameCard(private val ui: TwinUi, val button: TextView, frame: Drawable) : LinearLayout(ui.context) {
    private val icon = GameIcon(ui, 64)
    private val series = line(12, ui.soft)
    private val name = line(15, ui.ink, bold = true, lines = 2)
    private val facts = Wrap(ui, center = true, gap = 4).apply { minimumHeight = ui.dp(20) }
    private val maker = line(12, ui.soft)

    init {
        orientation = VERTICAL
        gravity = Gravity.CENTER_HORIZONTAL
        setPadding(ui.dp(10), ui.dp(10), ui.dp(10), ui.dp(10))
        background = ui.ripple(ui.raised(radius = 14))
        foreground = frame
        addView(icon, LayoutParams(ui.dp(64), ui.dp(64)).apply { bottomMargin = ui.dp(6) })
        addView(series)
        addView(name)
        addView(facts, LayoutParams(-1, -2).apply { setMargins(0, ui.dp(4), 0, ui.dp(4)) })
        addView(maker)
        // All cards of a row are as high as the highest one, with their buttons in one line.
        addView(Space(context), LayoutParams(1, 0, 1f))
        addView(button, LayoutParams(-2, -2).apply { topMargin = ui.dp(8) })
        button.foreground = null
        button.isFocusable = false
    }

    private fun line(size: Int, color: Int, bold: Boolean = false, lines: Int = 1) = ui.label("", size, color, bold).apply {
        gravity = Gravity.CENTER
        maxLines = lines
        ellipsize = TextUtils.TruncateAt.END
        setPadding(0, ui.dp(1), 0, ui.dp(1))
    }

    fun show(icon: Bitmap?, smooth: Boolean = false) = this.icon.show(icon, smooth)

    /** Until the icon is there. */
    fun blank() = icon.setImageDrawable(null)

    fun title(title: String) {
        val (first, rest) = splitTitle(title)
        series.text = first
        series.isVisible = first.isNotEmpty()
        name.text = rest
        contentDescription = title
    }

    /** The labels have room for one row, also as long as nobody has read the [cart]. */
    fun facts(maker: String, cart: CartInfo?, vararg more: String?) {
        facts.removeAllViews()
        listOfNotNull(cart?.region, cart?.size, *more).forEach { facts.addView(ui.badge(it)) }
        this.maker.text = listOfNotNull(maker.ifBlank { null }, cart?.code).joinToString("  ·  ")
    }
}
