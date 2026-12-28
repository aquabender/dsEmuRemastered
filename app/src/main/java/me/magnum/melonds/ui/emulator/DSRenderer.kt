package me.magnum.melonds.ui.emulator

import android.content.Context
import android.graphics.BitmapFactory
import android.opengl.GLES30
import android.opengl.GLUtils
import me.magnum.melonds.common.opengl.Shader
import me.magnum.melonds.common.opengl.ShaderFactory
import me.magnum.melonds.common.opengl.ShaderProgramSource
import me.magnum.melonds.common.opengl.VideoFilterShaderProvider
import me.magnum.melonds.impl.layout.ThorPanels
import me.magnum.melonds.impl.layout.Turn
import me.magnum.melonds.domain.model.Rect
import me.magnum.melonds.domain.model.RuntimeBackground
import me.magnum.melonds.domain.model.SCREEN_HEIGHT
import me.magnum.melonds.domain.model.VideoFiltering
import me.magnum.melonds.domain.model.layout.BackgroundMode
import me.magnum.melonds.domain.model.render.PresentFrameWrapper
import me.magnum.melonds.ui.emulator.model.RuntimeRendererConfiguration
import me.magnum.melonds.ui.emulator.render.EmulatorRenderer
import me.magnum.melonds.utils.BitmapUtils
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.math.roundToInt

class DSRenderer(private val context: Context) : EmulatorRenderer {

    private val configurationLock = Any()
    private var rendererConfiguration: RuntimeRendererConfiguration? = null
    private var mustUpdateConfiguration = false
    private var isBackgroundPositionDirty = false
    private var isBackgroundLoaded = false

    private var backgroundTexture = 0

    private val screenShaders = mutableMapOf<ShaderProgramSource, Shader>()
    // The upper LCD at 16:9 and 16:10, for pictures that were drawn wider than 4:3.
    private var horizonViewport: Rect? = null
    private var tallViewport: Rect? = null
    private var shape = 1f
    // See PresentFrameWrapper.sides.
    private var sides = 0
    /** Whether this panel shows more of the 3D world beside an LCD. */
    @Volatile var sidesVisible = false
        private set
    /** Where the upper left, the upper right and the lower left corner of that view go. */
    private val horizonCorners = FloatArray(6)
    private var passes = emptyList<Shader>()
    private lateinit var backgroundShader: Shader

    private var screensVbo = 0
    private var screensVao = 0

    private var backgroundVbo = 0
    private var backgroundVao = 0

    // Lock used when manipulating background properties
    private val backgroundLock = Any()
    private var background: RuntimeBackground? = null
    private var mustLoadBackground = false
    private var topScreenRect: Rect? = null
    private var bottomScreenRect: Rect? = null
    private var topAlpha: Float = 1f
    private var bottomAlpha: Float = 1f
    private var topOnTop: Boolean = false
    private var bottomOnTop: Boolean = false

    private var width = 0f
    private var height = 0f

    private var quarters = 0
    private var hasCorner = false
    /** The LCD that lies over the other one in a corner, with a thin edge. */
    private var corner: Rect? = null
    private val turn get() = Turn(quarters, width.toInt(), height.toInt())
    /** Where the whole picture of the panel goes while a menu needs the rest. Null means all of the panel. */
    @Volatile var miniature: Rect? = null

    private var backgroundWidth = 0
    private var backgroundHeight = 0

    override fun updateRendererConfiguration(newRendererConfiguration: RuntimeRendererConfiguration?) {
        synchronized(configurationLock) {
            rendererConfiguration = newRendererConfiguration
            mustUpdateConfiguration = true
        }
    }

    override fun setLeftRotationEnabled(enabled: Boolean) {
    }

    fun updateScreenAreas(
        topScreenRect: Rect?,
        bottomScreenRect: Rect?,
        topAlpha: Float,
        bottomAlpha: Float,
        topOnTop: Boolean,
        bottomOnTop: Boolean,
        horizonViewport: Rect? = null,
        tallViewport: Rect? = null,
        /** How often the pictures are turned clockwise by a quarter. All areas are those on the panel. */
        quarters: Int = 0,
        /** Whether the LCD on top lies in a corner of the other one. */
        hasCorner: Boolean = false,
    ) {
        synchronized(configurationLock) {
            this.quarters = quarters
            this.hasCorner = hasCorner
            this.horizonViewport = horizonViewport
            this.tallViewport = tallViewport
            this.topScreenRect = topScreenRect
            this.bottomScreenRect = bottomScreenRect
            this.topAlpha = topAlpha
            this.bottomAlpha = bottomAlpha
            this.topOnTop = topOnTop
            this.bottomOnTop = bottomOnTop
            mustUpdateConfiguration = true
        }
    }

    /** Where the picture of the touch LCD is, with what a wide view shows beside it. */
    val touchPicture: Rect? get() = synchronized(configurationLock) {
        bottomScreenRect?.let {
            if (sides and 4 != 0) turn.onPanel(beside(turn.upright(it), topScreenRect?.let(turn::upright), bottomOnTop)) else it
        }
    }

    /** The LCD with the room that a wide view has beside it. An LCD in the corner has none, and it takes none away. */
    private fun beside(lcd: Rect, other: Rect?, onTop: Boolean) = when {
        !hasCorner -> ThorPanels.beside(lcd, turn.width, other)
        onTop -> lcd
        else -> ThorPanels.beside(lcd, turn.width, null)
    }

    fun setBackground(background: RuntimeBackground) {
        synchronized(backgroundLock) {
            this.background = background
            mustLoadBackground = true
            isBackgroundPositionDirty = true
            isBackgroundLoaded = false
        }
    }

    /** The place of an upright point on the panel, from -1 to 1. */
    private fun viewportX(x: Int, y: Int) = turn.panelX(x.toFloat(), y.toFloat()) / width * 2f - 1f
    private fun viewportY(x: Int, y: Int) = 1f - turn.panelY(x.toFloat(), y.toFloat()) / height * 2f

    override fun onSurfaceCreated() {
        screenShaders.values.forEach { it.delete() }
        screenShaders.clear()
        passes = emptyList()
        GLES30.glClearColor(0f, 0f, 0f, 1f)
        GLES30.glClear(GLES30.GL_COLOR_BUFFER_BIT or GLES30.GL_DEPTH_BUFFER_BIT)
        GLES30.glDisable(GLES30.GL_CULL_FACE)

        // Setup textures
        val textures = IntArray(1)
        GLES30.glGenTextures(1, textures, 0)
        backgroundTexture = textures[0]

        GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, backgroundTexture)
        GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_WRAP_S, GLES30.GL_CLAMP_TO_EDGE)
        GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_WRAP_T, GLES30.GL_CLAMP_TO_EDGE)
        GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_MIN_FILTER, GLES30.GL_LINEAR)
        GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_MAG_FILTER, GLES30.GL_LINEAR)

        // Setup vertex buffers
        val vbos = IntArray(2)
        val vaos = IntArray(2)
        GLES30.glGenBuffers(2, vbos, 0)
        GLES30.glGenVertexArrays(2, vaos, 0)
        screensVbo = vbos[0]
        screensVao = vaos[0]

        backgroundVbo = vbos[1]
        backgroundVao = vaos[1]

        // Create background shader
        backgroundShader = ShaderFactory.createShaderProgram(ShaderProgramSource.BackgroundShader)

        synchronized(configurationLock) {
            mustUpdateConfiguration = true
        }
    }

    private fun applyRendererConfiguration() {
        updateScreenCoordinates()
        updateShader()
    }

    private fun updateScreenCoordinates() {
        // Indices:
        // 1                         2
        //   +-----------------------+ 4
        //   |                       |
        //   |                       |
        //   |                       |
        //   |                       |
        // 0 +-----------------------+
        //   3                         5
        // Texture is vertically flipped

        // The texture will have 2 empty lines between the screens. Take that into account when computing UVs
        val lineRelativeSize = 1f / (SCREEN_HEIGHT * 2 + 2).toFloat()

        sidesVisible = false
        val topRect = topScreenRect?.let {
            when {
                shape > 1.25f -> horizonViewport ?: ThorPanels.wide(it, true, false)
                shape > 1f -> tallViewport ?: ThorPanels.wide(it, true, false, rows = 10)
                else -> it
            }
        }
        // The shader decides about the shape of the test scene, so its edge is not known here.
        corner = (if (bottomOnTop) bottomScreenRect else topRect.takeIf { rendererConfiguration?.horizonWide != true }).takeIf { hasCorner }
        val uprightTop = topRect?.let(turn::upright)
        val uprightBottom = bottomScreenRect?.let(turn::upright)
        val top = uprightTop?.let {
            buildScreenVertexData(it, if (sides and 2 != 0) beside(it, uprightBottom, topOnTop) else it, 0f, 0.5f - lineRelativeSize, topAlpha)
        }
        val bottom = uprightBottom?.let {
            buildScreenVertexData(it, if (sides and 4 != 0) beside(it, uprightTop, bottomOnTop) else it, 0.5f + lineRelativeSize, 1f, bottomAlpha)
        }
        val (overScreenVertexData, underScreenVertexData) = if (bottomOnTop) bottom to top else top to bottom

        val vertexBufferSize = ((overScreenVertexData?.size ?: 0) + (underScreenVertexData?.size ?: 0)) * Float.SIZE_BYTES
        val vertexBuffer = ByteBuffer.allocateDirect(vertexBufferSize)
            .order(ByteOrder.nativeOrder())
            .asFloatBuffer()
            .apply {
                underScreenVertexData?.let { put(it) }
                overScreenVertexData?.let { put(it) }
                position(0)
            }

        GLES30.glBindVertexArray(screensVao)
        GLES30.glBindBuffer(GLES30.GL_ARRAY_BUFFER, screensVbo)
        GLES30.glBufferData(GLES30.GL_ARRAY_BUFFER, vertexBufferSize, vertexBuffer, GLES30.GL_STATIC_DRAW)
    }

    /** The LCD fills its rectangle. If it has more to show, the picture goes on beside it and fills [rect]. */
    private fun buildScreenVertexData(lcd: Rect, rect: Rect, v0: Float, v1: Float, alpha: Float): FloatArray {
        if (rect.width > lcd.width) sidesVisible = true
        val left = rect.x
        val right = rect.right
        val top = rect.y
        val bottom = rect.bottom

        val margin = if (sides and 1 != 0) ThorPanels.SIDE else 0
        fun column(x: Int) = (margin + (x - lcd.x) * 256f / lcd.width) / (256 + 2 * margin)
        val u0 = column(rect.x)
        val u1 = column(rect.right)

        return floatArrayOf(
            // Position                                              UVs      Alpha
            viewportX(left, bottom), viewportY(left, bottom),        u0, v1,  alpha,
            viewportX(left, top), viewportY(left, top),              u0, v0,  alpha,
            viewportX(right, top), viewportY(right, top),            u1, v0,  alpha,
            viewportX(left, bottom), viewportY(left, bottom),        u0, v1,  alpha,
            viewportX(right, top), viewportY(right, top),            u1, v0,  alpha,
            viewportX(right, bottom), viewportY(right, bottom),      u1, v1,  alpha,
        )
    }

    private fun updateShader() {
        // Match the exact under/over order used by updateScreenCoordinates. These
        // are logical LCDs, so swapping moves both the content and its filter.
        val top = topScreenRect?.let { original ->
            val filter = rendererConfiguration?.videoFiltering ?: VideoFiltering.NONE
            if (rendererConfiguration?.horizonWide == true) {
                val rect = turn.upright(horizonViewport ?: ThorPanels.wide(original, true, false))
                listOf(rect.x to rect.y, rect.right to rect.y, rect.x to rect.bottom).forEachIndexed { index, (x, y) ->
                    horizonCorners[2 * index] = viewportX(x, y)
                    horizonCorners[2 * index + 1] = viewportY(x, y)
                }
                when (filter) {
                    VideoFiltering.LINEAR -> ShaderProgramSource.HorizonLinear
                    VideoFiltering.SHARP -> ShaderProgramSource.HorizonSharp
                    else -> ShaderProgramSource.HorizonNearest
                }
            } else VideoFilterShaderProvider.getShaderSource(filter)
        }
        val bottom = bottomScreenRect?.let {
            VideoFilterShaderProvider.getShaderSource(rendererConfiguration?.touchFiltering ?: VideoFiltering.NONE)
        }
        val order = (if (bottomOnTop) listOfNotNull(top, bottom) else listOfNotNull(bottom, top))
            .map { if (sides and 1 != 0) it.wide else it }
        for (unused in screenShaders.keys - order.toSet()) screenShaders.remove(unused)?.delete()
        passes = order.map { source ->
            screenShaders.getOrPut(source) { ShaderFactory.createShaderProgram(source) }
        }
    }

    override fun onSurfaceChanged(width: Int, height: Int) {
        synchronized(configurationLock) {
            this.width = width.toFloat()
            this.height = height.toFloat()
            mustUpdateConfiguration = true
        }

        synchronized(backgroundLock) {
            isBackgroundPositionDirty = true
        }
    }

    override fun drawFrame(presentFrameWrapper: PresentFrameWrapper) {
        synchronized(configurationLock) {
            if (presentFrameWrapper.isValidFrame &&
                (presentFrameWrapper.shape != shape || presentFrameWrapper.sides != sides)) {
                shape = presentFrameWrapper.shape
                sides = presentFrameWrapper.sides
                mustUpdateConfiguration = true
            }
            if (mustUpdateConfiguration) {
                applyRendererConfiguration()
                mustUpdateConfiguration = false
            }
        }

        GLES30.glClear(GLES30.GL_COLOR_BUFFER_BIT or GLES30.GL_DEPTH_BUFFER_BIT)

        if (!presentFrameWrapper.isValidFrame) {
            return
        }

        val whole = Rect(0, 0, width.toInt(), height.toInt())
        val space = miniature ?: whole
        GLES30.glViewport(space.x, whole.height - space.bottom, space.width, space.height)

        synchronized(backgroundLock) {
            renderBackground()
        }

        passes.forEachIndexed { index, shader ->
            if (index == 1) corner?.let { clearAround(it, space, whole) }
            GLES30.glDisable(GLES30.GL_DEPTH_TEST)
            GLES30.glEnable(GLES30.GL_BLEND)
            GLES30.glBlendFunc(GLES30.GL_SRC_ALPHA, GLES30.GL_ONE_MINUS_SRC_ALPHA)

            GLES30.glBindVertexArray(screensVao)
            GLES30.glBindBuffer(GLES30.GL_ARRAY_BUFFER, screensVbo)

            shader.use()

            GLES30.glActiveTexture(GLES30.GL_TEXTURE0)
            GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, presentFrameWrapper.textureId)
            GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_MIN_FILTER, shader.textureFiltering)
            GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_MAG_FILTER, shader.textureFiltering)

            GLES30.glVertexAttribPointer(shader.attribPos, 2, GLES30.GL_FLOAT, false, 5 * Float.SIZE_BYTES, 0)
            GLES30.glVertexAttribPointer(shader.attribUv, 2, GLES30.GL_FLOAT, false, 5 * Float.SIZE_BYTES, 2 * Float.SIZE_BYTES)
            GLES30.glVertexAttribPointer(shader.attribAlpha, 1, GLES30.GL_FLOAT, false, 5 * Float.SIZE_BYTES, 4 * Float.SIZE_BYTES)
            GLES30.glUniform1i(shader.uniformTex, 0)
            if (shader.uniformHorizon >= 0) GLES30.glUniform2fv(shader.uniformHorizon, 3, horizonCorners, 0)
            GLES30.glDrawArrays(GLES30.GL_TRIANGLES, 6 * index, 6)

            GLES30.glBindVertexArray(0)
            GLES30.glBindBuffer(GLES30.GL_ARRAY_BUFFER, 0)
        }
    }

    /** The edge of a picture that lies over another one. */
    private fun clearAround(rect: Rect, space: Rect, whole: Rect) {
        val scale = space.width.toFloat() / whole.width
        val edge = maxOf(1f, minOf(whole.width, whole.height) * scale / 360)
        val left = (space.x + rect.x * scale - edge).roundToInt()
        val right = (space.x + rect.right * scale + edge).roundToInt()
        val top = (space.y + rect.y * scale - edge).roundToInt()
        val bottom = (space.y + rect.bottom * scale + edge).roundToInt()
        GLES30.glEnable(GLES30.GL_SCISSOR_TEST)
        GLES30.glScissor(left, whole.height - bottom, right - left, bottom - top)
        GLES30.glClear(GLES30.GL_COLOR_BUFFER_BIT)
        GLES30.glDisable(GLES30.GL_SCISSOR_TEST)
    }

    private fun renderBackground() {
        if (mustLoadBackground) {
            loadBackground()
            mustLoadBackground = false
        }

        if (!isBackgroundLoaded) {
            return
        }

        if (isBackgroundPositionDirty) {
            updateBackgroundPosition()
        }

        GLES30.glBindVertexArray(backgroundVao)
        GLES30.glBindBuffer(GLES30.GL_ARRAY_BUFFER, backgroundVbo)

        backgroundShader.use()

        GLES30.glActiveTexture(GLES30.GL_TEXTURE0)
        GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, backgroundTexture)

        GLES30.glVertexAttribPointer(backgroundShader.attribPos, 2, GLES30.GL_FLOAT, false, 4 * Float.SIZE_BYTES, 0)
        GLES30.glVertexAttribPointer(backgroundShader.attribUv, 2, GLES30.GL_FLOAT, false, 4 * Float.SIZE_BYTES, 2 * Float.SIZE_BYTES)
        GLES30.glUniform1i(backgroundShader.uniformTex, 0)

        GLES30.glDrawArrays(GLES30.GL_TRIANGLES, 0, 6)
    }

    private fun loadBackground() {
        val background = background ?: return

        background.background?.uri?.let {
            val backgroundSampleSize = BitmapUtils.calculateMinimumSampleSize(context, it, width.roundToInt(), height.roundToInt())

            val bitmapResult = runCatching {
                context.contentResolver.openInputStream(it)?.let { stream ->
                    val options = BitmapFactory.Options().apply {
                        inSampleSize = backgroundSampleSize
                    }

                    BitmapFactory.decodeStream(stream, null, options)
                }
            }

            val bitmap = bitmapResult.getOrNull() ?: return

            GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, backgroundTexture)
            GLUtils.texImage2D(GLES30.GL_TEXTURE_2D, 0, bitmap, 0)
            bitmap.recycle()

            backgroundWidth = bitmap.width
            backgroundHeight = bitmap.height

            isBackgroundLoaded = true
            isBackgroundPositionDirty = true
        }
    }

    private fun updateBackgroundPosition() {
        val background = background ?: return
        val coords = getBackgroundCoords(background.mode, backgroundWidth, backgroundHeight)

        val vertexData = floatArrayOf(
            // Position             UVs
            coords[0], coords[1],   0f, 1f,
            coords[2], coords[3],   0f, 0f,
            coords[4], coords[5],   1f, 0f,
            coords[6], coords[7],   0f, 1f,
            coords[8], coords[9],   1f, 0f,
            coords[10], coords[11], 1f, 1f,
        )

        val vertexBufferSize = vertexData.size * Float.SIZE_BYTES
        val vertexBuffer = ByteBuffer.allocateDirect(vertexBufferSize)
            .order(ByteOrder.nativeOrder())
            .asFloatBuffer()
            .put(vertexData)
            .position(0)

        GLES30.glBindVertexArray(backgroundVao)
        GLES30.glBindBuffer(GLES30.GL_ARRAY_BUFFER, backgroundVbo)
        GLES30.glBufferData(GLES30.GL_ARRAY_BUFFER, vertexBufferSize, vertexBuffer, GLES30.GL_STATIC_DRAW)

        isBackgroundPositionDirty = false
    }

    private fun getBackgroundCoords(backgroundMode: BackgroundMode, backgroundWidth: Int, backgroundHeight: Int): Array<Float> {
        val backgroundAspectRatio = backgroundWidth / backgroundHeight.toFloat()
        val screenAspectRatio = width / height

        return when (backgroundMode) {
            BackgroundMode.STRETCH -> {
                arrayOf(
                    -1f, -1f,
                    -1f, 1f,
                    1f, 1f,
                    -1f, -1f,
                    1f, 1f,
                    1f, -1f
                )
            }
            BackgroundMode.FIT_CENTER -> {
                if (screenAspectRatio > backgroundAspectRatio) {
                    val scaleFactor = width / backgroundWidth
                    val relativeBackgroundWidth = height / (backgroundHeight * scaleFactor) * 2f
                    arrayOf(
                        -(relativeBackgroundWidth / 2f), -1f,
                        -(relativeBackgroundWidth / 2f), 1f,
                        relativeBackgroundWidth / 2f, 1f,
                        -(relativeBackgroundWidth / 2f), -1f,
                        relativeBackgroundWidth / 2f, 1f,
                        relativeBackgroundWidth / 2f, -1f
                    )
                } else {
                    val scaleFactor = height / backgroundHeight
                    val relativeBackgroundHeight = width / (backgroundWidth * scaleFactor) * 2f
                    arrayOf(
                        -1f, -(relativeBackgroundHeight / 2f),
                        -1f, relativeBackgroundHeight / 2f,
                        1f, relativeBackgroundHeight / 2f,
                        -1f, -(relativeBackgroundHeight / 2f),
                        1f, relativeBackgroundHeight / 2f,
                        1f, -(relativeBackgroundHeight / 2f)
                    )
                }
            }
            BackgroundMode.FIT_LEFT -> {
                if (screenAspectRatio > backgroundAspectRatio) {
                    val scaleFactor = width / backgroundWidth
                    val relativeBackgroundWidth = height / (backgroundHeight * scaleFactor) * 2f
                    arrayOf(
                        -1f, -1f,
                        -1f, 1f,
                        -1 + relativeBackgroundWidth, 1f,
                        -1f, -1f,
                        -1 + relativeBackgroundWidth, 1f,
                        -1 + relativeBackgroundWidth, -1f
                    )
                } else {
                    val scaleFactor = height / backgroundHeight
                    val relativeBackgroundHeight = width / (backgroundWidth * scaleFactor) * 2f
                    arrayOf(
                        -1f, -(relativeBackgroundHeight / 2f),
                        -1f, relativeBackgroundHeight / 2f,
                        1f, relativeBackgroundHeight / 2f,
                        -1f, -(relativeBackgroundHeight / 2f),
                        1f, relativeBackgroundHeight / 2f,
                        1f, -(relativeBackgroundHeight / 2f)
                    )
                }
            }
            BackgroundMode.FIT_RIGHT -> {
                if (screenAspectRatio > backgroundAspectRatio) {
                    val scaleFactor = width / backgroundWidth
                    val relativeBackgroundWidth = height / (backgroundHeight * scaleFactor) * 2f
                    arrayOf(
                        1f - relativeBackgroundWidth, -1f,
                        1f - relativeBackgroundWidth, 1f,
                        1f, 1f,
                        1f - relativeBackgroundWidth, -1f,
                        1f, 1f,
                        1f, -1f
                    )
                } else {
                    val scaleFactor = height / backgroundHeight
                    val relativeBackgroundHeight = width / (backgroundWidth * scaleFactor) * 2f
                    arrayOf(
                        -1f, -(relativeBackgroundHeight / 2f),
                        -1f, relativeBackgroundHeight / 2f,
                        1f, relativeBackgroundHeight / 2f,
                        -1f, -(relativeBackgroundHeight / 2f),
                        1f, relativeBackgroundHeight / 2f,
                        1f, -(relativeBackgroundHeight / 2f)
                    )
                }
            }
            BackgroundMode.FIT_TOP -> {
                if (screenAspectRatio > backgroundAspectRatio) {
                    val scaleFactor = width / backgroundWidth
                    val relativeBackgroundWidth = height / (backgroundHeight * scaleFactor) * 2f
                    arrayOf(
                        -(relativeBackgroundWidth / 2f), -1f,
                        -(relativeBackgroundWidth / 2f), 1f,
                        relativeBackgroundWidth / 2f, 1f,
                        -(relativeBackgroundWidth / 2f), -1f,
                        relativeBackgroundWidth / 2f, 1f,
                        relativeBackgroundWidth / 2f, -1f
                    )
                } else {
                    val scaleFactor = height / backgroundHeight
                    val relativeBackgroundHeight = width / (backgroundWidth * scaleFactor) * 2f
                    arrayOf(
                        -1f, 1f - relativeBackgroundHeight,
                        -1f, 1f,
                        1f, 1f,
                        -1f, 1f - relativeBackgroundHeight,
                        1f, 1f,
                        1f, 1f - relativeBackgroundHeight
                    )
                }
            }
            BackgroundMode.FIT_BOTTOM -> {
                if (screenAspectRatio > backgroundAspectRatio) {
                    val scaleFactor = width / backgroundWidth
                    val relativeBackgroundWidth = height / (backgroundHeight * scaleFactor) * 2f
                    arrayOf(
                        -(relativeBackgroundWidth / 2f), -1f,
                        -(relativeBackgroundWidth / 2f), 1f,
                        relativeBackgroundWidth / 2f, 1f,
                        -(relativeBackgroundWidth / 2f), -1f,
                        relativeBackgroundWidth / 2f, 1f,
                        relativeBackgroundWidth / 2f, -1f
                    )
                } else {
                    val scaleFactor = height / backgroundHeight
                    val relativeBackgroundHeight = width / (backgroundWidth * scaleFactor) * 2f
                    arrayOf(
                        -1f, -1f,
                        -1f, -1f + relativeBackgroundHeight,
                        1f, -1f + relativeBackgroundHeight,
                        -1f, -1f,
                        1f, -1f + relativeBackgroundHeight,
                        1f, -1f
                    )
                }
            }
        }
    }
}