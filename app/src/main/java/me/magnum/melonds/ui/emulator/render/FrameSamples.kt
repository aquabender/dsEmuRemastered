package me.magnum.melonds.ui.emulator.render

import kotlin.math.ceil

/** Times CPU work through the last eglSwapBuffers. Does not measure physical scanout. */
internal class FrameSamples(private val capacity: Int = 240) {
    private val durations = LongArray(capacity)
    private var count = 0
    private var index = 0
    private var previous = 0L

    data class Snapshot(val count: Int, val p95Millis: Double)

    @Synchronized fun add(startNs: Long, durationNs: Long) {
        if (durationNs < 0L) return
        if (startNs - previous > 500_000_000L) {
            count = 0
            index = 0
        }
        previous = startNs
        durations[index] = durationNs
        index = (index + 1) % capacity
        if (count < capacity) count++
    }

    @Synchronized fun reset() {
        count = 0
        index = 0
        previous = 0
    }

    @Synchronized fun snapshot(): Snapshot? {
        if (count == 0) return null
        val sorted = durations.copyOf(count)
        sorted.sort()
        return Snapshot(count, sorted[ceil(.95 * count).toInt() - 1] / 1_000_000.0)
    }
}
