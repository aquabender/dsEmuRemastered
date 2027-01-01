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
import me.magnum.melonds.profiles.GameColor
import me.magnum.melonds.profiles.TwinUi

/**
 * What lies behind a page. The light look begins with the color of the game and gets calm below that. The dark one is a
 * blurred [picture] of the game, or else its color.
 */
internal class Backdrop(private val ui: TwinUi, picture: Bitmap? = null) : Drawable() {
    private val paint = Paint(Paint.FILTER_BITMAP_FLAG or Paint.DITHER_FLAG)
    private val image = if (ui.dark) picture?.let(Glass::of) else null
    private val part = Rect()

    override fun onBoundsChange(bounds: Rect) {
        val (from, to) = if (ui.dark) GameColor.mix(ui.accent, ui.paper, .78) to bounds.height() * .8f else GameColor.tint(ui.game) to ui.dp(230f)
        paint.shader = if (image != null) null
            else LinearGradient(0f, bounds.top.toFloat(), 0f, bounds.top + to, from, ui.paper, Shader.TileMode.CLAMP)
        if (image == null || bounds.isEmpty) return
        // As much of the picture as fits the shape of the page.
        val wide = minOf(image.width, image.height * bounds.width() / bounds.height()).coerceAtLeast(1)
        val high = minOf(image.height, image.width * bounds.height() / bounds.width()).coerceAtLeast(1)
        part.set(0, 0, wide, high)
        part.offset((image.width - wide) / 2, (image.height - high) / 2)
    }

    override fun draw(canvas: Canvas) {
        if (image == null) canvas.drawRect(bounds, paint) else canvas.drawBitmap(image, part, bounds, paint)
    }

    override fun setAlpha(alpha: Int) {
        paint.alpha = alpha
        invalidateSelf()
    }

    override fun setColorFilter(filter: ColorFilter?) {}

    @Deprecated("Deprecated in Java")
    override fun getOpacity() = PixelFormat.TRANSLUCENT
}

/** Makes a small, soft and dark copy of a picture. Stretched over a page, it is calm enough for light text. */
internal object Glass {
    private const val WIDTH = 48
    private const val HEIGHT = 36
    private const val NIGHT = 0xff0a0e18.toInt()
    /** The most light that any place of it has. Text is easy to read on that, also where a card makes it lighter. */
    const val MOST_LIGHT = .055

    fun of(picture: Bitmap): Bitmap {
        var small = picture
        // In steps, because Android only looks at four pixels for each new one.
        while (small.width > 3 * WIDTH) small = small.scale(small.width / 2, small.height / 2)
        small = small.scale(WIDTH, HEIGHT)
        val pixels = IntArray(WIDTH * HEIGHT)
        small.getPixels(pixels, 0, WIDTH, 0, 0, WIDTH, HEIGHT)
        return Bitmap.createBitmap(darken(blur(pixels, WIDTH, HEIGHT)), WIDTH, HEIGHT, Bitmap.Config.ARGB_8888)
    }

    /** Every pixel gets the mean of those around it. Three rounds look like a real blur. */
    fun blur(pixels: IntArray, width: Int, height: Int, radius: Int = 2): IntArray {
        fun pass(from: IntArray, step: Int, count: Int, place: (Int) -> Int, start: (Int) -> Int) = IntArray(from.size) { index ->
            val at = place(index)
            (16 downTo 0 step 8).fold(0xff) { color, shift ->
                var sum = 0
                for (near in at - radius..at + radius) sum += from[start(index) + near.coerceIn(0, count - 1) * step] shr shift and 255
                color shl 8 or (sum + radius) / (2 * radius + 1)
            }
        }
        var result = pixels
        repeat(3) {
            result = pass(result, 1, width, { it % width }, { it - it % width })
            result = pass(result, width, height, { it / width }, { it % width })
        }
        return result
    }

    /** Dark enough for its brightest place. */
    fun darken(pixels: IntArray): IntArray {
        val brightest = pixels.maxBy(GameColor::luminance)
        var share = .62
        while (share < .96 && GameColor.luminance(GameColor.mix(brightest, NIGHT, share)) > MOST_LIGHT) share += .02
        return IntArray(pixels.size) { GameColor.mix(pixels[it], NIGHT, share) }
    }
}
