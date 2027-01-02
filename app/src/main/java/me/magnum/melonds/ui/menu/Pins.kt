package me.magnum.melonds.ui.menu

import android.content.Context

/**
 * The settings that the player wants on the first page of the menu, each as "tab/title". They are the same for all games.
 * Nothing about a setting is stored here: its own tab still builds it.
 */
internal class Pins(context: Context) {
    private val prefs = context.getSharedPreferences("thor_dual", Context.MODE_PRIVATE)
    private var all: Set<String> = prefs.getStringSet("pins", null) ?: setOf("Graphics/Picture", "Sound/Volume")

    /** Hears which setting has changed its place. */
    var told: (String) -> Unit = {}

    operator fun contains(pin: String) = pin in all

    /** The titles that are pinned from one tab. */
    fun of(tab: String): Set<String> = all.filter { it.startsWith("$tab/") }.mapTo(mutableSetOf()) { it.substringAfter('/') }

    fun toggle(pin: String) {
        all = if (pin in all) all - pin else all + pin
        prefs.edit().putStringSet("pins", all).apply()
        told(pin)
    }
}
