package me.magnum.melonds.ui.romlist

import android.content.Context
import android.graphics.Rect
import android.util.AttributeSet
import android.view.View
import androidx.core.view.children
import androidx.recyclerview.widget.GridLayoutManager
import androidx.recyclerview.widget.RecyclerView

/**
 * The cards. Whichever way the pad gets to them, it starts on the chosen one. By itself, Android would put it on the first
 * card or on the nearest one, and that would choose another game.
 */
class LibraryGrid(context: Context, attributes: AttributeSet?) : RecyclerView(context, attributes) {
    private val chosen get() = children.firstOrNull { it.isSelected }

    override fun addFocusables(views: ArrayList<View>, direction: Int, focusableMode: Int) {
        val start = if (hasFocus()) null else chosen
        if (start != null) start.addFocusables(views, direction, focusableMode) else super.addFocusables(views, direction, focusableMode)
    }

    override fun onRequestFocusInDescendants(direction: Int, previouslyFocusedRect: Rect?): Boolean =
        chosen?.requestFocus(direction, previouslyFocusedRect) == true || super.onRequestFocusInDescendants(direction, previouslyFocusedRect)
}

/**
 * Android drops a card that is out of sight as soon as it lays out the grid again, for example because another card has
 * got its texts. If the pad is on its way to that card, the pad is lost. So a part of the card comes into sight at once,
 * and only the rest of the way is smooth.
 */
class LibraryLayout(context: Context) : GridLayoutManager(context, 2) {
    override fun requestChildRectangleOnScreen(
        parent: RecyclerView, child: View, rect: Rect, immediate: Boolean, focusedChildVisible: Boolean,
    ): Boolean {
        val part = child.height / 3
        val below = child.top + part - (height - paddingBottom)
        val above = child.bottom - part - paddingTop
        if (below > 0) parent.scrollBy(0, below) else if (above < 0) parent.scrollBy(0, above)
        val moves = super.requestChildRectangleOnScreen(parent, child, rect, immediate, focusedChildVisible)
        // What is left of an earlier way would take the card out of sight again.
        if (!moves) parent.stopScroll()
        return moves
    }
}
