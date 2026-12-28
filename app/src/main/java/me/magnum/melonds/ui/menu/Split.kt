package me.magnum.melonds.ui.menu

import me.magnum.melonds.domain.model.Rect

/**
 * How the menu and the game share one panel. The menu gets one part of it, and the whole panel is a [picture] in the
 * other, with a [caption] below.
 */
internal data class Split(val menu: Rect, val picture: Rect, val caption: Rect) {
    companion object {
        private const val CAPTION = 30
        private const val MARGIN = 10

        /** Null if there is too little room for both. All sizes are in pixels, and [dp] is how many of them make one dp. */
        fun of(width: Int, height: Int, dp: Float): Split? {
            if (width <= 0 || height <= 0) return null
            val beside = width >= height
            fun share(length: Int, least: Int, most: Int) =
                (length / 2).coerceIn((least * dp).toInt(), (most * dp).toInt()).takeIf { length - it >= 200 * dp }
            val menu: Rect
            val rest: Rect
            if (beside) {
                val size = share(width, 400, 620) ?: return null
                menu = Rect(0, 0, size, height)
                rest = Rect(size, 0, width - size, height)
            } else {
                val size = share(height, 360, 620) ?: return null
                menu = Rect(0, height - size, width, size)
                rest = Rect(0, 0, width, height - size)
            }
            val margin = (MARGIN * dp).toInt()
            val caption = (CAPTION * dp).toInt()
            val scale = minOf((rest.width - 2f * margin) / width, (rest.height - 2f * margin - caption) / height)
            if (scale <= 0) return null
            val w = (width * scale).toInt()
            val h = (height * scale).toInt()
            val picture = Rect(rest.x + (rest.width - w) / 2, rest.y + (rest.height - caption - h) / 2, w, h)
            return Split(menu, picture, Rect(rest.x + margin, picture.bottom, rest.width - 2 * margin, caption))
        }
    }
}
