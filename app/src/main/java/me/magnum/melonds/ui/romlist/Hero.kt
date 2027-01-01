package me.magnum.melonds.ui.romlist

import android.content.Context
import android.graphics.Bitmap
import android.graphics.drawable.BitmapDrawable
import android.graphics.drawable.GradientDrawable
import android.text.TextUtils
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.LinearLayout
import androidx.core.graphics.Insets
import androidx.core.view.isVisible
import androidx.core.widget.TextViewCompat
import me.magnum.melonds.profiles.TwinUi
import me.magnum.melonds.ui.menu.GameIcon
import me.magnum.melonds.ui.menu.Wrap

/** The chosen game on the upper panel: its last scene over the whole panel, its name, and what the keys do. */
internal class Hero(context: Context) {
    private val ui = TwinUi(context)
    private val scene = ImageView(context).apply { scaleType = ImageView.ScaleType.CENTER_CROP }
    /** The picture before this one, for the moment in which it fades away. */
    private val before = ImageView(context).apply { scaleType = ImageView.ScaleType.CENTER_CROP }
    private val icon = GameIcon(ui, 132)
    private val name = text(34).apply {
        typeface = ui.heavy
        maxLines = 1
        gravity = Gravity.CENTER_VERTICAL
        ellipsize = TextUtils.TruncateAt.END
        TextViewCompat.setAutoSizeTextTypeUniformWithConfiguration(this, 18, 34, 1, TypedValue.COMPLEX_UNIT_SP)
    }
    private val line = text(17)
    private val hints = Wrap(ui, gap = 10)
    private val words = ui.column().apply {
        addView(name, LinearLayout.LayoutParams(-1, ui.dp(50)))
        addView(line)
        addView(hints, LinearLayout.LayoutParams(-1, -2).apply { topMargin = ui.dp(12) })
    }
    private var about = ""

    val view = FrameLayout(context).apply {
        setBackgroundColor(0xff0c0f16.toInt())
        addView(scene, FrameLayout.LayoutParams(-1, -1))
        addView(before, FrameLayout.LayoutParams(-1, -1))
        // White letters need something dark behind them, whatever the scene is.
        addView(View(context).apply {
            background = GradientDrawable(GradientDrawable.Orientation.BOTTOM_TOP,
                intArrayOf(0xe6080b12.toInt(), 0xb3080b12.toInt(), 0x00080b12))
        }, FrameLayout.LayoutParams(-1, ui.dp(260), Gravity.BOTTOM))
        addView(icon, FrameLayout.LayoutParams(ui.dp(132), ui.dp(132), Gravity.CENTER).apply { bottomMargin = ui.dp(70) })
        addView(words, FrameLayout.LayoutParams(-1, -2, Gravity.BOTTOM))
    }

    private fun text(size: Int) = ui.label("", size, 0xffffffff.toInt()).apply { setPadding(0, 0, 0, 0) }

    fun inset(room: Insets) = words.setPadding(ui.dp(34) + room.left, 0, ui.dp(34) + room.right, ui.dp(24) + room.bottom)

    /** [about] is the line below the name. */
    fun show(title: String, about: String, keys: List<Pair<String, String>>) {
        this.about = about
        name.text = title
        ask(null)
        hints.removeAllViews()
        for ((key, does) in keys) hints.addView(text(15).apply {
            typeface = ui.medium
            text = "$key   $does"
            background = ui.tile(0x38ffffff, radius = 18)
            setPadding(ui.dp(15), ui.dp(7), ui.dp(15), ui.dp(7))
        })
    }

    /** Puts a question in the place of the line below the name. Null brings that back. */
    fun ask(question: String?) {
        line.text = question ?: about
        line.setTextColor(if (question == null) 0xffe3e7ef.toInt() else 0xffffb4ab.toInt())
    }

    /** The last scene, or else the icon on the color of the game. Null for both is an empty library. */
    fun picture(picture: Bitmap?, icon: Bitmap?, smooth: Boolean, color: Int) {
        this.icon.isVisible = picture == null && icon != null
        if (picture == null) this.icon.show(icon, smooth)
        before.setImageDrawable(scene.drawable)
        before.alpha = 1f
        before.animate().alpha(0f).setDuration(160)
        // The picture of a state is as small as the screen of a DS. Its pixels stay pixels.
        scene.setImageDrawable(if (picture == null) sky(color) else BitmapDrawable(view.resources, picture).apply { isFilterBitmap = picture.width > 256 })
    }
}
