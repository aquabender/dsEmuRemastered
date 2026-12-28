package me.magnum.melonds.ui.emulator.input

import me.magnum.melonds.MelonEmulator
import me.magnum.melonds.domain.model.Input
import me.magnum.melonds.domain.model.Point

class MelonTouchHandler : IInputListener {
    private var synthetic = false
    val pens = PenTools { point ->
        if (point == null) {
            if (synthetic) {
                MelonEmulator.onInputUp(Input.TOUCHSCREEN)
                MelonEmulator.onScreenRelease()
            }
            synthetic = false
        } else {
            if (!synthetic) MelonEmulator.onInputDown(Input.TOUCHSCREEN)
            synthetic = true
            MelonEmulator.onScreenTouch(point.x, point.y)
        }
    }

    private val held = mutableSetOf<Input>()

    /** How often the pictures are turned clockwise by a quarter. */
    var quarters = 0
        set(value) {
            if (field != value) releaseButtons()
            field = value
            pens.quarters = value
        }

    /** The cross points to what the player sees, so it turns with the pictures. */
    private fun turned(key: Input): Input {
        val index = CROSS.indexOf(key)
        return if (index < 0) key else CROSS[Math.floorMod(index - quarters, CROSS.size)]
    }

    fun releaseButtons() {
        held.forEach { MelonEmulator.onInputUp(it) }
        held.clear()
    }

    private var isLidClosed = false

    override fun onKeyPress(key: Input) {
        if (key == Input.TOUCHSCREEN) pens.direct(true)
        if (key == Input.HINGE) {
            handleHingePress()
        } else {
            val button = turned(key)
            if (key != Input.TOUCHSCREEN) held.add(button)
            MelonEmulator.onInputDown(button)
        }
    }

    override fun onKeyReleased(key: Input) {
        if (key == Input.TOUCHSCREEN) pens.direct(false)
        val button = turned(key)
        held.remove(button)
        if (key != Input.HINGE) {
            MelonEmulator.onInputUp(button)
        }
    }

    override fun onTouch(point: Point) {
        MelonEmulator.onScreenTouch(point.x, point.y)
    }

    private fun handleHingePress() {
        isLidClosed = !isLidClosed
        if (isLidClosed) {
            MelonEmulator.onInputDown(Input.HINGE)
        } else {
            MelonEmulator.onInputUp(Input.HINGE)
        }
    }

    private companion object {
        val CROSS = listOf(Input.UP, Input.RIGHT, Input.DOWN, Input.LEFT)
    }
}