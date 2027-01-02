package me.magnum.melonds.ui.menu

import kotlin.math.abs

/**
 * Where the pad is in a page. Each row of a page is a list of places, given by the middle of each.
 * Row -1 is the tabs above the page.
 */
internal class MenuCursor {
    var row = 0
        private set
    var place = 0
        private set
    /** The column that the pad was last moved to, so that it stays there on the way down. */
    private var column: Int? = null

    fun start(onTabs: Boolean = false) {
        row = if (onTabs) -1 else 0
        place = 0
        column = null
    }

    /** A finger was here. The pad goes on from the same place. */
    fun go(row: Int, place: Int, rows: List<List<Int>>) {
        this.row = row
        this.place = place
        column = rows[row][place]
    }

    /** What the pad was on is somewhere else now. */
    fun follow(row: Int, place: Int) {
        if (row == this.row && place == this.place) return
        this.row = row
        this.place = place
        column = null
    }

    fun vertical(by: Int, rows: List<List<Int>>) {
        row = (row + by).coerceIn(-1, rows.lastIndex)
        val places = rows.getOrNull(row).orEmpty()
        place = column?.let { wanted -> places.indices.minByOrNull { abs(places[it] - wanted) } } ?: 0
    }

    fun sideways(by: Int, rows: List<List<Int>>) {
        val places = rows.getOrNull(row) ?: return
        if (place + by !in places.indices) return
        place += by
        column = places[place]
    }

    /**
     * Goes along with its row after a page has changed. [same] are the rows with the title of that one. Without any, the
     * cursor stays as close as possible to its old place. An empty page is still loading.
     */
    fun fit(sizes: List<Int>, same: List<Int> = emptyList()) {
        if (sizes.isEmpty()) return
        row = same.minByOrNull { abs(it - row) } ?: row.coerceIn(-1, sizes.lastIndex)
        place = place.coerceIn(0, maxOf(0, (sizes.getOrNull(row) ?: 1) - 1))
    }
}
