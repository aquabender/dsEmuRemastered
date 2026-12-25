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
            if (key != Input.TOUCHSCREEN) held.add(key)
            MelonEmulator.onInputDown(key)
        }
    }

    override fun onKeyReleased(key: Input) {
        if (key == Input.TOUCHSCREEN) pens.direct(false)
        held.remove(key)
        if (key != Input.HINGE) {
            MelonEmulator.onInputUp(key)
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
}