package me.magnum.melonds.ui.romlist

import android.os.Build
import android.os.Bundle
import android.view.KeyEvent
import android.view.LayoutInflater
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import androidx.fragment.app.Fragment
import androidx.fragment.app.activityViewModels
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.lifecycleScope
import androidx.lifecycle.repeatOnLifecycle
import dagger.hilt.android.AndroidEntryPoint
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.flow.filterNotNull
import kotlinx.coroutines.launch
import me.magnum.melonds.domain.model.RomScanningStatus
import me.magnum.melonds.ui.menu.GameData
import javax.inject.Inject

/** The library. What is where is up to [LibraryPanels]. */
@AndroidEntryPoint
class LibraryFragment : Fragment() {
    @Inject internal lateinit var data: GameData
    private val model: RomListViewModel by activityViewModels()
    private val results = LibraryResults(this) { action -> panels?.tell(action) }
    private var panels: LibraryPanels? = null

    override fun onCreateView(inflater: LayoutInflater, container: ViewGroup?, savedInstanceState: Bundle?): View =
        FrameLayout(requireContext()).apply {
            // Without a focused view, Android takes the first press of the cross after a touch for itself.
            isFocusable = true
            isFocusableInTouchMode = true
            if (Build.VERSION.SDK_INT >= 26) defaultFocusHighlightEnabled = false
        }

    override fun onViewCreated(view: View, savedInstanceState: Bundle?) {
        super.onViewCreated(view, savedInstanceState)
        val panels = LibraryPanels(requireActivity() as RomListActivity, viewLifecycleOwner, view as FrameLayout, model, data, results)
        this.panels = panels
        view.requestFocus()
        ViewCompat.setOnApplyWindowInsetsListener(view) { _, insets ->
            panels.inset(insets.getInsets(WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout()))
            insets
        }
        viewLifecycleOwner.lifecycleScope.launch {
            viewLifecycleOwner.repeatOnLifecycle(Lifecycle.State.STARTED) {
                launch { model.romScanningStatus.collectLatest { panels.scanning(it == RomScanningStatus.SCANNING) } }
                launch { model.roms.filterNotNull().collectLatest(panels::update) }
                launch { model.onRomIconFilteringChanged.collectLatest { panels.redraw() } }
            }
        }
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

    /** Gets every key and every move of a stick first. True if it was for the library. */
    fun onKey(event: KeyEvent) = panels?.key(event) == true
    fun onMotion(event: MotionEvent) = panels?.motion(event) == true
}
