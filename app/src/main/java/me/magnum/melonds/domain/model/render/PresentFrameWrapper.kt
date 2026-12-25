package me.magnum.melonds.domain.model.render

data class PresentFrameWrapper(
    var isValidFrame: Boolean = false,
    var textureId: Int = 0,
    /** How much wider than 4:3 the upper LCD has to be shown. */
    var shape: Float = 1f,
)