package me.magnum.melonds.ui.emulator

import android.app.Activity
import android.app.ActivityOptions
import android.content.Intent
import android.hardware.display.DisplayManager
import android.os.Build
import android.view.Display
import androidx.core.content.ContextCompat
import me.magnum.melonds.impl.layout.SecondaryDisplaySelector
import me.magnum.melonds.impl.layout.ThorSettings
import me.magnum.melonds.impl.layout.panel

/** Decide window ownership before creating an emulation session. LCD roles are resolved separately. */
fun Activity.launchGame(intent: Intent) {
    if (!launchOnPrimary(intent)) startActivity(intent)
}

internal fun Activity.launchOnPrimary(intent: Intent, library: Boolean = false): Boolean {
    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
        val current = ContextCompat.getDisplayOrDefault(this)
        val manager = getSystemService(DisplayManager::class.java)
        val primary = manager.getDisplay(Display.DEFAULT_DISPLAY)
        val settings = ThorSettings(this)
        // A presentation-only launch panel can host a Presentation, but the default display
        // usually cannot. Let the emulator own the default window when both form our pair.
        if (primary != null && primary.isValid && primary.state != Display.STATE_OFF &&
            current.displayId != primary.displayId && !settings.single &&
            manager.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION).any { it.displayId == current.displayId }) {
            val candidates = SecondaryDisplaySelector().candidates(this)
            val route = settings.route(current.panel(), candidates.map { it.panel() })
            val assignedUpper = route.peer?.id == primary.displayId && !route.hostUpper
            if ((library && assignedUpper) || (!library && (route.peer?.id == primary.displayId || route.identify))) {
                val options = ActivityOptions.makeBasic().setLaunchDisplayId(primary.displayId)
                try {
                    startActivity(intent, options.toBundle())
                    return true
                } catch (_: SecurityException) {
                    // The system may forbid cross-display launches.
                } catch (_: IllegalArgumentException) {
                    // Display topology changed during launch.
                }
            }
        }
    }
    return false
}
