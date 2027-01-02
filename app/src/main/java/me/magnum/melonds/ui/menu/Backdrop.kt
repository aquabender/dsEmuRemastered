package me.magnum.melonds.ui.menu

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.ColorFilter
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.PixelFormat
import android.graphics.Rect
import android.graphics.Shader
import android.graphics.drawable.Drawable
import androidx.core.graphics.scale
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import kotlin.math.exp
import kotlin.math.sqrt
import me.magnum.melonds.profiles.GameColor
import me.magnum.melonds.profiles.TwinUi

/**
 * What lies behind a page. The light look begins with the color of the game and gets calm below that. Behind the dark one
 * is a picture of the game, seen through [glass], or else its color.
 */
internal class Backdrop(private val ui: TwinUi, glass: Bitmap? = null) : Drawable() {
    private val paint = Paint(Paint.FILTER_BITMAP_FLAG or Paint.DITHER_FLAG)
    private val glass = glass?.takeIf { ui.dark }
    private val shade = Paint()
    private val part = Rect()

    override fun onBoundsChange(bounds: Rect) {
        if (bounds.isEmpty) return
        val top = bounds.top.toFloat()
        if (glass == null) {
            val (from, to) = if (ui.dark) GameColor.mix(ui.accent, ui.paper, .78) to bounds.height() * .8f else GameColor.tint(ui.game) to ui.dp(230f)
            paint.shader = LinearGradient(0f, top, 0f, top + to, from, ui.paper, Shader.TileMode.CLAMP)
            return
        }
        shade.shader = LinearGradient(0f, top + ui.dp(56f), 0f, top + ui.dp(126f), Glass.NIGHT and 0xffffff, Glass.SHADE, Shader.TileMode.CLAMP)
        // As much of the picture as fits the shape of the page.
        val wide = minOf(glass.width, glass.height * bounds.width() / bounds.height()).coerceAtLeast(1)
        val high = minOf(glass.height, glass.width * bounds.height() / bounds.width()).coerceAtLeast(1)
        part.set(0, 0, wide, high)
        part.offset((glass.width - wide) / 2, (glass.height - high) / 2)
    }

    override fun draw(canvas: Canvas) {
        if (glass == null) return canvas.drawRect(bounds, paint)
        canvas.drawBitmap(glass, part, bounds, paint)
        canvas.drawRect(bounds, shade)
    }

    override fun setAlpha(alpha: Int) {
        paint.alpha = alpha
        shade.alpha = alpha
        invalidateSelf()
    }

    override fun setColorFilter(filter: ColorFilter?) {}

    @Deprecated("Deprecated in Java")
    override fun getOpacity() = PixelFormat.TRANSLUCENT
}

/**
 * Makes a small, soft and dark copy of a picture. Stretched over a page, it still shows the place in the game, and light
 * text is easy to read on it.
 */
internal object Glass {
    /** The smaller this is, the more blurred is a page. */
    private const val HEIGHT = 180
    const val NIGHT = 0xff0a0e18.toInt()
    /** Lies over the glass below the tabs, because the cards there add some light of their own. */
    const val SHADE = 0x300a0e18
    /** The most light that any place has. */
    const val MOST_LIGHT = .115

    suspend fun of(picture: Bitmap): Bitmap = withContext(Dispatchers.Default) {
        val width = (HEIGHT * picture.width / picture.height).coerceIn(1, 3 * HEIGHT)
        var small = picture
        // In steps, because Android only looks at four pixels for each new one.
        while (small.width > 2 * width) small = small.scale(small.width / 2, small.height / 2)
        small = small.scale(width, HEIGHT)
        val pixels = IntArray(width * HEIGHT)
        small.getPixels(pixels, 0, width, 0, 0, width, HEIGHT)
        Bitmap.createBitmap(darken(blur(pixels, width, HEIGHT)), width, HEIGHT, Bitmap.Config.ARGB_8888)
    }

    /** Every pixel gets the mean of those around it. Three rounds look like a real blur. */
    fun blur(pixels: IntArray, width: Int, height: Int, radius: Int = 2): IntArray {
        var from = pixels.copyOf()
        var to = IntArray(pixels.size)
        repeat(3) {
            spread(from, to, width, 1, height, width, radius)
            spread(to, from, height, width, width, 1, radius)
        }
        return from
    }

    /** One direction of it: [lines] with [count] pixels each, which are [step] apart. The sums move along with the pixel. */
    private fun spread(from: IntArray, to: IntArray, count: Int, step: Int, lines: Int, next: Int, radius: Int) {
        val size = 2 * radius + 1
        for (line in 0 until lines) {
            val start = line * next
            var red = 0
            var green = 0
            var blue = 0
            for (near in -radius..radius) {
                val pixel = from[start + near.coerceIn(0, count - 1) * step]
                red += pixel shr 16 and 255
                green += pixel shr 8 and 255
                blue += pixel and 255
            }
            for (at in 0 until count) {
                to[start + at * step] = 0xff shl 24 or ((red + radius) / size shl 16) or ((green + radius) / size shl 8) or (blue + radius) / size
                val comes = from[start + minOf(at + radius + 1, count - 1) * step]
                val goes = from[start + maxOf(at - radius, 0) * step]
                red += (comes shr 16 and 255) - (goes shr 16 and 255)
                green += (comes shr 8 and 255) - (goes shr 8 and 255)
                blue += (comes and 255) - (goes and 255)
            }
        }
    }

    /**
     * As dark as the text on it needs it, and no darker. All of it gets so much darker that most places fit, and only the
     * brightest ones lose more. Otherwise a white sign would make the whole picture black.
     */
    fun darken(pixels: IntArray): IntArray {
        val some = pixels.filterIndexed { index, _ -> index % 8 == 0 }.sortedBy(GameColor::luminance)
        val bright = some[some.size * 17 / 20]
        var share = .42
        while (share < .92 && GameColor.luminance(GameColor.mix(bright, NIGHT, share)) > .8 * MOST_LIGHT) share += .02
        val enough = .7 * MOST_LIGHT
        val rest = MOST_LIGHT - enough
        return IntArray(pixels.size) {
            val color = GameColor.mix(pixels[it], NIGHT, share)
            val light = GameColor.luminance(color)
            if (light <= enough) color
            else GameColor.mix(0xff shl 24, color, sqrt((enough + rest * (1 - exp((enough - light) / rest))) / light))
        }
    }
}
