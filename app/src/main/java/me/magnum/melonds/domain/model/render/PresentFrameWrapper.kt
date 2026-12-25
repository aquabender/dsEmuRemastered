package me.magnum.melonds.domain.model.render

data class PresentFrameWrapper(
    var isValidFrame: Boolean = false,
    var textureId: Int = 0,
    /** How much wider than 4:3 the upper LCD has to be shown. */
    var shape: Float = 1f,
    /** Bit 0: the frame has space beside the LCDs. Bits 1 and 2: the upper and lower LCD use it. */
    var sides: Int = 0,
)