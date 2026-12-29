package me.magnum.melonds.ui.emulator.render

import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.os.BatteryManager
import android.os.Process
import me.magnum.melonds.MelonEmulator
import kotlin.math.abs

/**
 * What a game costs while it is played: the processor time of the whole app for each picture, and what the battery says.
 * Gets a reading every second. A second with a pause or with fast forward in it does not count.
 */
internal class PlayCost(private val capacity: Int = 60) {
    /** [played] is [MelonEmulator.getPlayed]. The others are null if the device does not say. */
    data class Reading(val cpuMs: Long, val played: Long, val milliwatts: Int?, val celsius: Float?, val charging: Boolean)

    private data class Second(val cpuMs: Long, val frames: Long, val milliwatts: Int?)

    private val seconds = ArrayDeque<Second>()
    private var last: Reading? = null

    @Synchronized fun add(reading: Reading) {
        val before = last
        last = reading
        if (before == null) return
        // The upper half counts the breaks. If there was one, the difference is far more than this.
        val frames = reading.played - before.played
        if (frames !in 1..MAX_FRAMES || reading.cpuMs < before.cpuMs) return
        if (seconds.size == capacity) seconds.removeFirst()
        seconds.addLast(Second(reading.cpuMs - before.cpuMs, frames, reading.milliwatts))
    }

    @Synchronized fun reset() {
        seconds.clear()
        last = null
    }

    /** For the menu, or null if nothing was read yet. */
    @Synchronized fun summary(): String? {
        val now = last ?: return null
        val temperature = now.celsius?.let { "battery %.0f °C".format(it) }
        if (seconds.size < ENOUGH) {
            return listOfNotNull("Processor time and power: play for a few seconds first", temperature).joinToString("  ·  ")
        }
        val perFrame = seconds.sumOf { it.cpuMs }.toDouble() / seconds.sumOf { it.frames }
        val power = seconds.mapNotNull { it.milliwatts }
        return listOfNotNull(
            "Last ${seconds.size} s: %.1f ms processor time per picture".format(perFrame),
            when {
                now.charging -> "power only without the charger"
                power.size * 2 < seconds.size -> null
                else -> "%.1f W".format(power.average() / 1000)
            },
            temperature,
        ).joinToString("  ·  ")
    }

    companion object {
        private const val MAX_FRAMES = 1000L
        private const val ENOUGH = 5

        /**
         * Android asks for microamperes, negative while the battery drains. Some devices give milliamperes or the other sign.
         * A device that shows a game needs far more than 20 mA, so a smaller number can only be in milliamperes.
         */
        fun milliwatts(current: Int, millivolts: Int): Int? {
            if (current == 0 || current == Int.MIN_VALUE || millivolts !in 2_500..20_000) return null
            val size = abs(current.toLong())
            val microamps = if (size < 20_000) size * 1000 else size
            return (microamps * millivolts / 1_000_000).toInt().takeIf { it in 1..60_000 }
        }

        fun read(context: Context): Reading {
            // Android keeps the last message about the battery. Nobody has to wait for it.
            val battery = context.registerReceiver(null, IntentFilter(Intent.ACTION_BATTERY_CHANGED))
            val charging = (battery?.getIntExtra(BatteryManager.EXTRA_PLUGGED, 0) ?: 0) != 0
            val current = context.getSystemService(BatteryManager::class.java)
                ?.getIntProperty(BatteryManager.BATTERY_PROPERTY_CURRENT_NOW) ?: 0
            return Reading(
                cpuMs = Process.getElapsedCpuTime(),
                played = MelonEmulator.getPlayed(),
                milliwatts = if (charging) null else milliwatts(current, battery?.getIntExtra(BatteryManager.EXTRA_VOLTAGE, 0) ?: 0),
                celsius = battery?.getIntExtra(BatteryManager.EXTRA_TEMPERATURE, 0)?.takeIf { it != 0 }?.let { it / 10f },
                charging = charging,
            )
        }
    }
}
