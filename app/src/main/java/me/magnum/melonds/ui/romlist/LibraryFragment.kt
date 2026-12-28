package me.magnum.melonds.ui.romlist

import android.os.Bundle
import android.view.KeyEvent
import android.view.LayoutInflater
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import androidx.core.view.isVisible
import androidx.fragment.app.Fragment
import androidx.fragment.app.activityViewModels
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.lifecycleScope
import androidx.lifecycle.repeatOnLifecycle
import dagger.hilt.android.AndroidEntryPoint
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.flow.filterNotNull
import kotlinx.coroutines.launch
import me.magnum.melonds.databinding.LibraryFragmentBinding
import me.magnum.melonds.domain.model.RomScanningStatus
import me.magnum.melonds.profiles.TwinUi
import me.magnum.melonds.ui.menu.GameData
import javax.inject.Inject

/** All games as cards. What belongs to the chosen one is up to [LibraryPanels]. */
@AndroidEntryPoint
class LibraryFragment : Fragment() {
    @Inject internal lateinit var data: GameData
    private val model: RomListViewModel by activityViewModels()
    private val results = LibraryResults(this) { action -> panels?.tell(action) }
    private lateinit var binding: LibraryFragmentBinding
    private var panels: LibraryPanels? = null

    override fun onCreateView(inflater: LayoutInflater, container: ViewGroup?, savedInstanceState: Bundle?): View {
        binding = LibraryFragmentBinding.inflate(inflater, container, false)
        return binding.root
    }

    override fun onViewCreated(view: View, savedInstanceState: Bundle?) {
        super.onViewCreated(view, savedInstanceState)
        val activity = requireActivity() as RomListActivity
        val ui = TwinUi(activity)
        val panels = LibraryPanels(activity, viewLifecycleOwner, binding.listRoms, binding.textHint, model, data, results, activity::play)
        this.panels = panels
        binding.layoutSheet.background = ui.tile(ui.rim, ui.edge, 15)
        binding.layoutSheet.clipToOutline = true
        binding.textRomListEmpty.setTextColor(ui.soft)
        binding.swipeRefreshRoms.setColorSchemeColors(ui.blue)
        binding.swipeRefreshRoms.setProgressBackgroundColorSchemeColor(ui.card)
        binding.swipeRefreshRoms.setOnRefreshListener { model.refreshRoms() }
        viewLifecycleOwner.lifecycleScope.launch {
            viewLifecycleOwner.repeatOnLifecycle(Lifecycle.State.STARTED) {
                launch {
                    model.romScanningStatus.collectLatest {
                        binding.swipeRefreshRoms.isRefreshing = it == RomScanningStatus.SCANNING
                        showWhetherEmpty()
                    }
                }
                launch {
                    model.roms.filterNotNull().collectLatest {
                        panels.update(it)
                        showWhetherEmpty()
                    }
                }
                launch { model.onRomIconFilteringChanged.collectLatest { panels.redraw() } }
            }
        }
    }

    private fun showWhetherEmpty() {
        binding.textRomListEmpty.isVisible = !binding.swipeRefreshRoms.isRefreshing && model.roms.value?.isEmpty() == true
    }

    override fun onResume() {
        super.onResume()
        panels?.resume()
    }

    override fun onPause() {
        panels?.pause()
        super.onPause()
    }

    override fun onDestroyView() {
        panels?.close()
        panels = null
        super.onDestroyView()
    }

    /** The window has the focus. */
    fun onFront() {
        panels?.front()
    }

    /** The games are in another order now. */
    fun onSorted() {
        panels?.begin()
    }

    /** Gets every key and every move of a stick first. True if it was for the tabs. */
    fun onKey(event: KeyEvent) = panels?.key(event) == true
    fun onMotion(event: MotionEvent) = panels?.motion(event) == true
}
