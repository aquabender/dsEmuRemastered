package me.magnum.melonds.ui.romlist

import android.annotation.SuppressLint
import android.graphics.Bitmap
import android.graphics.Outline
import android.graphics.drawable.GradientDrawable
import android.text.TextUtils
import android.view.Gravity
import android.view.View
import android.view.ViewOutlineProvider
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.LinearLayout
import androidx.core.view.isVisible
import me.magnum.melonds.profiles.GameColor
import me.magnum.melonds.profiles.TwinUi
import me.magnum.melonds.ui.menu.GameIcon
import me.magnum.melonds.ui.menu.color
import me.magnum.melonds.ui.menu.splitTitle

/** The color of a game from top to bottom, for the place of a picture that is not there. */
internal fun sky(color: Int) = GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
    intArrayOf(GameColor.mix(color, GameColor.WHITE, .25), GameColor.mix(color, GameColor.INK, .35)))

/** A game with its last scene and its name. One that was never played shows its icon on its color. */
@SuppressLint("ViewConstructor")
internal class GameTile(private val ui: TwinUi) : LinearLayout(ui.context) {
    private val scene = ImageView(context).apply {
        scaleType = ImageView.ScaleType.CENTER_CROP
        clipToOutline = true
        outlineProvider = object : ViewOutlineProvider() {
            override fun getOutline(view: View, outline: Outline) = outline.setRoundRect(0, 0, view.width, view.height, ui.dp(17f))
        }
    }
    private val small = GameIcon(ui, 36)
    private val large = GameIcon(ui, 68)
    private val frame = object : FrameLayout(context) {
        override fun onMeasure(widthSpec: Int, heightSpec: Int) {
            val inner = MeasureSpec.getSize(widthSpec) - paddingLeft - paddingRight
            super.onMeasure(widthSpec, MeasureSpec.makeMeasureSpec(inner * 3 / 4 + paddingTop + paddingBottom, MeasureSpec.EXACTLY))
        }
    }
    private val name = ui.label("", 13).apply {
        typeface = ui.medium
        gravity = Gravity.CENTER_HORIZONTAL
        setLines(2)
        ellipsize = TextUtils.TruncateAt.END
        setPadding(ui.dp(4), ui.dp(3), ui.dp(4), ui.dp(2))
    }

    init {
        orientation = VERTICAL
        ui.dp(5).let { frame.setPadding(it, it, it, it) }
        frame.foreground = ui.frame(21)
        frame.addView(scene, FrameLayout.LayoutParams(-1, -1))
        frame.addView(small, FrameLayout.LayoutParams(ui.dp(36), ui.dp(36), Gravity.BOTTOM or Gravity.START)
            .apply { ui.dp(7).let { setMargins(it, it, it, it) } })
        frame.addView(large, FrameLayout.LayoutParams(ui.dp(68), ui.dp(68), Gravity.CENTER))
        addView(frame, LayoutParams(-1, -2))
        addView(name, LayoutParams(-1, -2))
        isClickable = true
    }

    fun title(title: String) {
        name.text = splitTitle(title).second
        contentDescription = title
    }

    fun show(icon: Bitmap?, smooth: Boolean, picture: Bitmap?) {
        small.show(icon, smooth)
        large.show(icon, smooth)
        small.isVisible = picture != null
        large.isVisible = picture == null
        scene.setImageBitmap(picture)
        scene.background = if (picture == null) sky(icon?.color ?: GameColor.NONE) else null
    }
}
