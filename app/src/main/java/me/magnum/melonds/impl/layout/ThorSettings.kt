package me.magnum.melonds.impl.layout

import android.content.Context
import android.os.Build
import android.view.Display
import androidx.core.content.edit

class ThorSettings(context: Context) {
    private val prefs = context.getSharedPreferences("thor_dual", Context.MODE_PRIVATE)
    private val thor = Build.MODEL.contains("Thor", ignoreCase = true)
    val enabled get() = prefs.getBoolean("enabled", thor)
    val integer get() = prefs.getBoolean("integer", false)
    val average get() = prefs.getBoolean("average", true)
    val single get() = prefs.getBoolean("single", false)

    fun enable() = prefs.edit { putBoolean("enabled", true) }
    fun toggleInteger() = prefs.edit { putBoolean("integer", !integer) }
    fun toggleAverage() = prefs.edit { putBoolean("average", !average) }
    fun singleScreen() = prefs.edit { putBoolean("enabled", true); putBoolean("single", true) }
    fun reset() = prefs.edit {
        putBoolean("enabled", true)
        putBoolean("single", false)
        remove("upper")
        remove("lower")
    }

    fun assign(upper: Panel, lower: Panel) = prefs.edit {
        putBoolean("enabled", true)
        putBoolean("single", false)
        putString("upper", upper.key)
        putString("lower", lower.key)
    }

    fun route(host: Panel, peers: List<Panel>): Routing {
        val upper = prefs.getString("upper", null)
        val lower = prefs.getString("lower", null)
        val saved = if (upper != null && lower != null) PanelPair(upper, lower) else null
        return ThorPanels.route(host, peers, saved, single, thor)
    }
}

fun Display.panel(): Panel {
    // Mode IDs, rotation, active refresh rate and connection order may all change.
    val sizes = supportedModes.map {
        val w = it.physicalWidth
        val h = it.physicalHeight
        "${maxOf(w, h)}x${minOf(w, h)}"
    }.distinct().sorted().joinToString()
    val key = "$name|${displayId == Display.DEFAULT_DISPLAY}|$sizes"
    return Panel(key, name, displayId)
}
