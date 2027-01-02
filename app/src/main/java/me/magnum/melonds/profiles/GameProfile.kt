package me.magnum.melonds.profiles

import kotlinx.serialization.Serializable
import kotlinx.serialization.json.Json
import me.magnum.melonds.domain.model.Point
import java.io.InputStream
import java.security.MessageDigest
import kotlin.math.hypot
import kotlin.math.pow
import kotlin.math.roundToInt

@Serializable
data class GameKey(val code: String, val region: String, val revision: Int, val sha256: String) {
    companion object {
        // Read the decompressed DS file, not the container, filename or partial achievements hash.
        fun read(input: InputStream, checkActive: () -> Unit = {}): GameKey {
            val digest = MessageDigest.getInstance("SHA-256")
            val bytes = ByteArray(65536)
            val header = ByteArray(32)
            var filled = 0
            while (true) {
                checkActive()
                val count = input.read(bytes)
                if (count < 0) break
                val take = minOf(header.size - filled, count)
                bytes.copyInto(header, filled, 0, take)
                filled += take
                digest.update(bytes, 0, count)
            }
            require(filled == header.size) { "Incomplete DS header" }
            val code = String(header, 12, 4, Charsets.US_ASCII).map {
                if (it in 'A'..'Z' || it in '0'..'9') it else '#'
            }.joinToString("")
            return GameKey(code, code.last().toString(), header[30].toInt() and 255,
                digest.digest().joinToString("") { "%02x".format(it) })
        }
    }
}

enum class Field(val title: String, val default: Int, val range: IntRange, vararg val labels: String) {
    layout("Layout", 0, 0..1, "Classic", "Touch Focus"),
    steering("Left stick", 0, 0..1, "Game controls", "Stylus"),
    centerX("Center X", 128, 0..255),
    centerY("Center Y", 96, 0..191),
    radius("Radius · px", 64, 1..192),
    deadZone("Dead zone · %", 12, 1..70),
    curve("Response · %", 100, 50..300),
    cursor("Right stick", 0, 0..1, "Game controls", "Cursor"),
    press("Cursor press", 0, 0..3, "R2", "L2", "R1", "L1"),
    pad("Lower stylus pad", 0, 0..2, "Off", "Hold L2", "Hold R2"),
    scale3d("3D resolution", 0, 0..8, "Global", "1× GL", "2×", "3×", "4×", "5×", "6×", "7×", "8×"),
    topFilter("Top LCD filter", 0, 0..3, "Global", "Nearest", "Linear", "Sharp"),
    touchFilter("Touch LCD filter", 0, 0..3, "Global", "Nearest", "Linear", "Sharp"),
    widescreen("Widescreen", 0, 0..3, "Off", "16:10", "16:9", "Wide 3D"),
    // Both only count on one panel. The turn is clockwise.
    large("Large screen", 0, 0..1, "Top screen", "Touch screen"),
    turn("Turn", 0, 0..3, "0°", "90°", "180°", "270°"),
    textures("Textures", 0, 0..2, "Original", "Smooth", "Sharp"),
    shadows("Soft shadows", 0, 0..2, "Off", "Soft", "Strong"),
    rim("Rim light", 0, 0..2, "Off", "Soft", "Strong"),
    sun("Sun shadows", 0, 0..2, "Off", "Soft", "Strong"),
    letters("Letters", 0, 0..3, "Original", "Smooth", "Remastered", "Re-Game");

    fun describe(value: Int) = labels.getOrNull(value) ?: value.toString()
}

@Serializable
data class GameProfile(
    val version: Int,
    val game: GameKey,
    val values: Map<String, Int>,
    val overrides: Map<String, Int> = emptyMap(),
    val cameraRule: String? = null,
    val assetPackId: String? = null,
    val patchId: String? = null,
) {
    operator fun get(field: Field) = overrides[field.name] ?: values[field.name] ?: field.default

    private val sameTrigger get() = this[Field.cursor] != 0 && this[Field.pad] != 0 && this[Field.press] == 2 - this[Field.pad]

    /** With one setting changed. The cursor and the stylus pad cannot share a trigger, so the other one moves away. */
    fun with(field: Field, value: Int): GameProfile {
        val next = copy(overrides = overrides + (field.name to value))
        return when {
            !next.sameTrigger -> next
            field == Field.press -> next.with(Field.pad, 3 - next[Field.pad])
            else -> next.with(Field.press, 1 - next[Field.press])
        }
    }

    fun validated(expected: GameKey): GameProfile {
        require(version == 2) { "Unsupported profile version" }
        require(expected == game) { "Different game or ROM revision" }
        require(game.sha256.matches(Regex("[a-f0-9]{64}")) && game.revision in 0..255 &&
            game.code.matches(Regex("[A-Z0-9#]{4}")) && game.region == game.code.takeLast(1))
        for (map in listOf(values, overrides)) for ((key, value) in map) {
            val field = Field.entries.find { it.name == key } ?: error("Unsupported field: $key")
            require(value in field.range) { "Invalid $key" }
        }
        for (id in listOfNotNull(cameraRule, assetPackId, patchId)) {
            require(id.matches(Regex("[A-Za-z0-9_-]{1,64}"))) { "Invalid reserved identifier" }
        }
        require(cameraRule != HorizonCamera.ID || game == HorizonCamera.game) {
            "Horizon camera requires the verified Prism Horizon build"
        }
        require(!sameTrigger) { "Choose different cursor and pad triggers" }
        return this
    }

    fun encode() = Json.encodeToString(serializer(), validated(game))

    companion object {
        private const val LIMIT = 16384

        fun empty(key: GameKey) = GameProfile(2, key, emptyMap())

        fun read(input: InputStream, key: GameKey): GameProfile {
            val bytes = ByteArray(LIMIT + 1)
            var count = 0
            while (count < bytes.size) {
                val more = input.read(bytes, count, bytes.size - count)
                if (more < 0) break
                count += more
            }
            require(count < 2 || bytes[0] != 'P'.code.toByte() || bytes[1] != 'K'.code.toByte()) {
                "this is a zip file. Packs have their own import"
            }
            require(count <= LIMIT) { "Profile exceeds 16 KiB" }
            return decode(bytes.decodeToString(0, count, throwOnInvalidSequence = true), key)
        }

        fun decode(text: String, key: GameKey): GameProfile {
            require(text.length <= LIMIT) { "Profile exceeds 16 KiB" }
            val parsed = Json.decodeFromString(serializer(), text)
            // v1 stored the same units but used a different name for the radial dead zone.
            val current = if (parsed.version == 1) {
                require(parsed.overrides.isEmpty() && "deadZone" !in parsed.values)
                parsed.copy(version = 2, values = parsed.values.mapKeys {
                    if (it.key == "deadZonePercent") "deadZone" else it.key
                })
            } else parsed
            return current.validated(key)
        }
    }
}

/** A single synthetic pen. A finger preempts it until the stick returns to neutral. */
class Steering(private val send: (Point?) -> Unit) {
    var profile: GameProfile? = null
        set(value) {
            cancel()
            blocked = finger
            field = value
        }
    var finger = false
        private set
    private var active = false
    private var blocked = false
    val enabled get() = profile?.get(Field.steering) == 1

    fun finger(down: Boolean) {
        if (down) cancel()
        finger = down
    }

    fun cancel() {
        blocked = true
        if (active) send(null)
        active = false
    }

    fun move(x: Float, y: Float) {
        val config = profile ?: return
        if (!enabled) return
        if (!x.isFinite() || !y.isFinite()) return cancel()
        val magnitude = hypot(x, y)
        val dead = config[Field.deadZone] / 100f
        if (magnitude <= dead * 0.75f) {
            cancel()
            blocked = finger
            return
        }
        if (blocked || finger || (!active && magnitude <= dead)) return
        active = true
        send(project(config, x, y))
    }

    companion object {
        fun project(config: GameProfile, x: Float, y: Float): Point {
            val mag = hypot(x, y)
            val dead = config[Field.deadZone] / 100f
            val distance = ((mag - dead) / (1 - dead)).coerceIn(0f, 1f)
                .pow(config[Field.curve] / 100f) * config[Field.radius]
            val scale = if (mag > 0) distance / mag else 0f
            return Point(
                (config[Field.centerX] + x * scale).roundToInt().coerceIn(0, 255),
                (config[Field.centerY] + y * scale).roundToInt().coerceIn(0, 191),
            )
        }
    }
}
