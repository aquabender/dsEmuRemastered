package me.magnum.melonds.impl.layout

import android.content.Context
import android.os.Build
import android.view.Display
import androidx.core.content.edit

class ThorSettings(context: Context) {
    private val prefs = context.getSharedPreferences("thor_dual", Context.MODE_PRIVATE)
    private val thor = Build.MODEL.contains("Thor", ignoreCase = true)
    val enabled get() = prefs.getBoolean("enabled", thor)
    // Positive shrinks the upper panel, negative shrinks the lower.
    var widthTrim: Int
        get() = prefs.getInt("widthTrim", 0).coerceIn(-60, 60)
        set(value) { prefs.edit { putInt("widthTrim", value.coerceIn(-60, 60)) } }

    val integer get() = prefs.getBoolean("integer", false)
    val average get() = prefs.getBoolean("average", true)
    val single get() = prefs.getBoolean("single", false)

    /** How both screens share one panel, for all games. */
    var one: OnePanel
        get() = OnePanel(
            OnePanel.Kind.entries.getOrElse(prefs.getInt("oneKind", -1)) { OnePanel.Kind.STACKED },
            prefs.getInt("oneGap", 0).coerceIn(0, 192), prefs.getInt("oneSmall", 2).coerceIn(0, 3), prefs.getInt("oneCorner", 1).coerceIn(0, 3),
        )
        set(value) = prefs.edit {
            putInt("oneKind", value.kind.ordinal)
            putInt("oneGap", value.gap)
            putInt("oneSmall", value.small)
            putInt("oneCorner", value.corner)
        }

    fun enable() = prefs.edit { putBoolean("enabled", true) }
    fun toggleInteger() = prefs.edit { putBoolean("integer", !integer) }
    fun toggleAverage() = prefs.edit { putBoolean("average", !average) }
    fun singleScreen() = prefs.edit { putBoolean("enabled", true); putBoolean("single", true) }
    /** An assignment by hand still counts after playing on one panel. */
    fun bothPanels() = prefs.edit { putBoolean("enabled", true); putBoolean("single", false) }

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
