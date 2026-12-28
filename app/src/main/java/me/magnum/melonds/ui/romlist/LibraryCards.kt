package me.magnum.melonds.ui.romlist

import android.content.Context
import android.os.Build
import android.view.KeyEvent
import android.view.ViewGroup
import androidx.core.view.children
import androidx.recyclerview.widget.DiffUtil
import androidx.recyclerview.widget.GridLayoutManager
import androidx.recyclerview.widget.RecyclerView
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Job
import kotlinx.coroutines.launch
import me.magnum.melonds.R
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.profiles.TwinUi
import me.magnum.melonds.ui.menu.GameCard
import me.magnum.melonds.ui.menu.GameData
import me.magnum.melonds.ui.menu.title

/** The cards of the games. What is on a cartridge is read when its card comes into view. */
internal class LibraryCards(
    private val context: Context,
    private val ui: TwinUi,
    private val scope: CoroutineScope,
    private val data: GameData,
    private val library: LibraryPanels,
) : RecyclerView.Adapter<LibraryCards.Holder>() {
    private var games = emptyList<Rom>()

    fun show(next: List<Rom>) {
        val before = games
        games = next
        DiffUtil.calculateDiff(object : DiffUtil.Callback() {
            override fun getOldListSize() = before.size
            override fun getNewListSize() = next.size
            override fun areItemsTheSame(old: Int, new: Int) = before[old].uri == next[new].uri
            override fun areContentsTheSame(old: Int, new: Int) = before[old] == next[new]
        }).dispatchUpdatesTo(this)
    }

    fun redraw() = notifyItemRangeChanged(0, games.size)

    /** Shows again which card is the chosen one, and whether the pad is there. */
    fun mark(grid: RecyclerView) = grid.children.forEach { (grid.getChildViewHolder(it) as Holder).mark() }

    override fun getItemCount() = games.size

    override fun onCreateViewHolder(parent: ViewGroup, type: Int) =
        Holder(GameCard(ui, ui.button("Play", primary = true, icon = R.drawable.menu_play) {}, ui.frame(14)))

    override fun onBindViewHolder(holder: Holder, position: Int) = holder.show(games[position])
    // A card that was out of view for a moment comes back without being filled again.
    override fun onViewAttachedToWindow(holder: Holder) = holder.mark()
    override fun onViewRecycled(holder: Holder) = holder.stop()

    inner class Holder(private val card: GameCard) : RecyclerView.ViewHolder(card) {
        private var game: Rom? = null
        private var loading: Job? = null

        init {
            card.layoutParams = GridLayoutManager.LayoutParams(-1, -2).apply { ui.dp(5).let { setMargins(it, it, it, it) } }
            card.isFocusable = true
            card.button.setOnClickListener { game?.let { library.play(it) } }
            card.setOnClickListener { game?.let { library.tap(it, card) } }
            card.setOnFocusChangeListener { _, focused -> if (focused) game?.let(library::select) }
            card.setOnKeyListener { _, code, event ->
                val plays = code == KeyEvent.KEYCODE_BUTTON_A || code == KeyEvent.KEYCODE_DPAD_CENTER || code == KeyEvent.KEYCODE_ENTER
                if (plays && event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) game?.let { library.play(it) }
                plays
            }
        }

        fun show(next: Rom) {
            if (game?.uri != next.uri) card.blank()
            game = next
            card.title(next.title)
            facts(next)
            mark()
            loading?.cancel()
            loading = scope.launch {
                launch { card.show(data.icon(next), data.smoothIcons) }
                if (data.profiles.knownCart(next) == null) {
                    data.profiles.cart(context, next)
                    facts(next)
                }
            }
        }

        private fun facts(game: Rom) =
            card.facts(game.developerName, data.profiles.knownCart(game), if (game.isDsiWareTitle) "DSiWare" else null)

        fun mark() {
            val chosen = game?.uri == library.chosen
            card.isSelected = chosen
            card.isActivated = library.inside
            // After a finger, this is where the pad goes on.
            if (Build.VERSION.SDK_INT >= 26) card.isFocusedByDefault = chosen
        }

        fun stop() {
            loading?.cancel()
        }
    }
}
