package me.magnum.melonds.impl.layout

import android.content.Context
import android.hardware.display.DisplayManager
import android.view.Display
import androidx.core.content.ContextCompat
import androidx.core.content.getSystemService
import javax.inject.Inject

class SecondaryDisplaySelector @Inject constructor() {

    private companion object {
        val ExcludedDisplays = listOf(
            "HiddenDisplay", // Seems like a placeholder display present in some devices
            "WebRTC_ScreenCapture", // Used by apps that record the screen (e.g.: Discord)
        )
    }

    fun getSecondaryDisplay(context: Context): Display? = candidates(context).firstOrNull()

    fun candidates(context: Context): List<Display> {
        val host = ContextCompat.getDisplayOrDefault(context)
        val manager = context.getSystemService<DisplayManager>() ?: return emptyList()
        return manager.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION)
            .plus(hostFallback(manager))
            .filterNotNull()
            .distinctBy { it.displayId }
            .filter {
                it.displayId != host.displayId && it.isValid &&
                    it.state != Display.STATE_OFF && it.name !in ExcludedDisplays &&
                    !it.name.contains("capture", true) && !it.name.contains("record", true)
            }
            .sortedBy { it.panel().key }
    }

    // Android may omit the default panel from the presentation category on lower-panel launch.
    private fun hostFallback(manager: DisplayManager): Display? = manager.getDisplay(Display.DEFAULT_DISPLAY)
}
