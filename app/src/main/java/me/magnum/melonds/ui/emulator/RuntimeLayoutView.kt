package me.magnum.melonds.ui.emulator

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import me.magnum.melonds.ui.emulator.input.MelonTouchHandler
import android.util.AttributeSet
import android.view.MotionEvent
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import me.magnum.melonds.domain.model.Rect
import me.magnum.melonds.domain.model.layout.PositionedLayoutComponent
import me.magnum.melonds.impl.layout.OnePanel
import me.magnum.melonds.impl.layout.ThorPanels
import me.magnum.melonds.impl.layout.ThorSettings
import me.magnum.melonds.impl.layout.Turn
import androidx.core.view.isGone
import androidx.core.view.isVisible
import dagger.hilt.android.AndroidEntryPoint
import me.magnum.melonds.common.vibration.TouchVibrator
import me.magnum.melonds.domain.model.Input
import me.magnum.melonds.domain.model.input.SoftInputBehaviour
import me.magnum.melonds.domain.model.layout.LayoutComponent
import me.magnum.melonds.ui.common.LayoutView
import me.magnum.melonds.ui.emulator.input.ButtonsInputHandler
import me.magnum.melonds.ui.emulator.input.DpadInputHandler
import me.magnum.melonds.ui.emulator.input.FrontendInputHandler
import me.magnum.melonds.ui.emulator.input.IInputListener
import me.magnum.melonds.ui.emulator.input.SingleButtonInputHandler
import me.magnum.melonds.ui.emulator.input.TouchscreenInputHandler
import me.magnum.melonds.ui.emulator.input.view.ToggleableImageView
import me.magnum.melonds.ui.emulator.model.ConnectedControllersState
import me.magnum.melonds.ui.emulator.model.RuntimeInputLayoutConfiguration
import me.magnum.melonds.ui.layouteditor.model.LayoutTarget
import javax.inject.Inject

@AndroidEntryPoint
class RuntimeLayoutView(context: Context, attrs: AttributeSet? = null) : LayoutView(context, attrs) {

    @Inject
    lateinit var touchVibrator: TouchVibrator

    private var currentRuntimeLayout: RuntimeInputLayoutConfiguration? = null
    private var frontendInputHandler: IInputListener? = null
    private var systemInputHandler: IInputListener? = null
    private var isSoftInputVisible = true
    private var areScreensSwapped = false
    private var connectedControllersState: ConnectedControllersState = ConnectedControllersState.NoControllers

    fun setFrontendInputHandler(frontendInputHandler: FrontendInputHandler) {
        this.frontendInputHandler = frontendInputHandler
        updateInputs()
    }

    fun setSystemInputHandler(systemInputHandler: IInputListener) {
        this.systemInputHandler = systemInputHandler
        updateInputs()
    }

    fun setConnectedControllersState(state: ConnectedControllersState) {
        connectedControllersState = state
        updateVisibility()
    }

    fun toggleSoftInputVisibility() {
        isSoftInputVisible = !isSoftInputVisible
        setLayoutComponentToggleState(LayoutComponent.BUTTON_TOGGLE_SOFT_INPUT, isSoftInputVisible)
        updateVisibility()
    }

    fun swapScreens() {
        areScreensSwapped = !areScreensSwapped
        updateScreenInputs()
    }

    fun areScreensSwapped(): Boolean {
        return areScreensSwapped
    }

    fun setLayoutComponentToggleState(layoutComponent: LayoutComponent, isEnabled: Boolean) {
        val toggleableImageView = getLayoutComponentView(layoutComponent)?.view as? ToggleableImageView ?: return
        toggleableImageView.setToggleState(isEnabled)
    }

    fun instantiateLayout(runtimeLayout: RuntimeInputLayoutConfiguration, layoutTarget: LayoutTarget) {
        currentRuntimeLayout = runtimeLayout
        if (arrangement != null) {
            rebuildPanels()
            return
        }
        instantiateLayout(runtimeLayout.layout, layoutTarget)
        updateInputs()
        updateVisibility()
        setLayoutComponentToggleState(LayoutComponent.BUTTON_TOGGLE_SOFT_INPUT, isSoftInputVisible)
    }

    /** What decides where the LCDs are. Without it, the layout editor does. */
    private data class Arrangement(
        /** Whether this is the upper or the lower panel. Null means both LCDs on one usable panel. */
        val upper: Boolean?,
        val integer: Boolean,
        val trim: Int,
        val average: Boolean,
        val one: OnePanel,
        val quarters: Int,
        val wide: Boolean,
        val sides: Boolean,
    )

    private var arrangement: Arrangement? = null
    /** How often the pictures are turned clockwise by a quarter. */
    val quarters get() = arrangement?.quarters ?: 0
    /** Whether one LCD is large and the other one lies over it, in a corner. */
    val hasCorner get() = arrangement?.run { upper == null && one.kind == OnePanel.Kind.LARGE } == true
    private val guide = Paint(Paint.ANTI_ALIAS_FLAG)
    private val pens get() = (systemInputHandler as? MelonTouchHandler)?.pens
    var calibrating = false
        set(value) { field = value; invalidate() }

    override fun dispatchDraw(canvas: Canvas) {
        super.dispatchDraw(canvas)
        val tools = pens ?: return
        val touch = if (areScreensSwapped) LayoutComponent.TOP_SCREEN else LayoutComponent.BOTTOM_SCREEN
        for (component in listOf(LayoutComponent.TOP_SCREEN, LayoutComponent.BOTTOM_SCREEN)) {
            val turn = Turn(quarters, width, height)
            val rect = getLayoutComponentView(component)?.getRect()?.let(turn::upright) ?: continue
            if (rect.width <= 0) continue
            canvas.save()
            rect.run { x.toFloat() to y.toFloat() }.let { (left, top) -> canvas.translate(turn.panelX(left, top), turn.panelY(left, top)) }
            canvas.rotate(quarters * 90f)
            canvas.scale(rect.width / 256f, rect.height / 192f)
            guide.style = Paint.Style.STROKE
            guide.strokeWidth = 2f
            guide.color = 0xff52edcb.toInt()
            if (calibrating) {
                val y = if (arrangement?.upper == true) 182f else 10f
                canvas.drawLine(0f, y, 256f, y, guide)
                for (i in 0..16) {
                    val h = if (i % 4 == 0) 9f else 4f
                    canvas.drawLine(i * 16f, y - h, i * 16f, y + h, guide)
                }
            } else if (component == touch) {
                if (tools.advance()) postInvalidateOnAnimation()
                tools.pointer?.let {
                    val x = it.x + .5f
                    val y = it.y + .5f
                    guide.color = 0xff071b38.toInt()
                    canvas.drawCircle(x, y, 6f, guide)
                    guide.color = -1
                    guide.strokeWidth = 1f
                    canvas.drawCircle(x, y, 5f, guide)
                    canvas.drawLine(x - 8, y, x + 8, y, guide)
                    canvas.drawLine(x, y - 8, x, y + 8, guide)
                }
            } else if (tools.padVisible) {
                canvas.drawRect(1f, 1f, 255f, 191f, guide)
            }
            canvas.restore()
        }
    }
    private var lastArea: Rect? = null
    var onScreensLaidOut: (() -> Unit)? = null

    /**
     * With [upper] null, both LCDs share this panel. Swap is entirely independent. The rest only counts for one panel:
     * [quarters] turns the pictures, [wide] says that a widescreen view is on, and [sides] that it needs room beside any LCD.
     */
    fun configurePanels(settings: ThorSettings, upper: Boolean?, quarters: Int = 0, wide: Boolean = false, sides: Boolean = false) {
        if (!settings.enabled) return
        val next = Arrangement(upper, settings.integer, settings.widthTrim, settings.average, settings.one, quarters, wide, sides)
        if (next == arrangement) return
        arrangement = next
        rebuildPanels()
    }

    private fun contentArea(w: Int = width, h: Int = height): Rect {
        val cutout = ViewCompat.getRootWindowInsets(this)
            ?.getInsets(WindowInsetsCompat.Type.displayCutout())
        val x = cutout?.left ?: 0
        val y = cutout?.top ?: 0
        return Rect(x, y, w - x - (cutout?.right ?: 0), h - y - (cutout?.bottom ?: 0))
    }

    /** Where a picture of 16 to [rows] from the upper LCD goes. */
    fun wideViewport(rows: Int): Rect? = arrangement?.run {
        if (upper != null) return ThorPanels.wide(contentArea(), upper, areScreensSwapped, trim, rows)
        val turn = Turn(quarters, width, height)
        one.upright(quarters).wide(turn.upright(contentArea()), !areScreensSwapped, rows, integer)?.let(turn::onPanel)
    }

    private fun rebuildPanels(w: Int = width, h: Int = height) {
        releaseStylus()
        destroyLayout()
        if (currentRuntimeLayout == null) return
        val now = arrangement ?: return
        val area = contentArea(w, h)
        lastArea = area
        val turn = Turn(now.quarters, w, h)
        val (first, second) = now.run {
            if (upper != null) ThorPanels.viewports(area, upper, integer, trim)
            else one.upright(quarters).places(turn.upright(area), integer, wide, sides)
                .run { turn.onPanel(this.first) to this.second?.let(turn::onPanel) }
        }
        fun add(rect: Rect?, component: LayoutComponent, onTop: Boolean = false) {
            if (rect != null && rect.width > 0 && rect.height > 0) {
                views[component] = addPositionedLayoutComponent(PositionedLayoutComponent(rect, component, onTop = onTop))
            }
        }
        // Each new screen goes below the others.
        if (hasCorner) add(second, LayoutComponent.BOTTOM_SCREEN, onTop = true)
        add(first, LayoutComponent.TOP_SCREEN)
        if (!hasCorner) add(second, LayoutComponent.BOTTOM_SCREEN)
        isVisible = true
        updateScreenInputs()
    }

    override fun onMeasure(widthMeasureSpec: Int, heightMeasureSpec: Int) {
        // Both roots are MATCH_PARENT. Build LCD children before FrameLayout measures them.
        // Adding them in onSizeChanged leaves an initially empty Presentation at zero size.
        if (arrangement != null && currentRuntimeLayout != null) {
            val w = MeasureSpec.getSize(widthMeasureSpec)
            val h = MeasureSpec.getSize(heightMeasureSpec)
            if (contentArea(w, h) != lastArea) rebuildPanels(w, h)
        }
        super.onMeasure(widthMeasureSpec, heightMeasureSpec)
    }

    override fun onLayout(changed: Boolean, l: Int, t: Int, r: Int, b: Int) {
        super.onLayout(changed, l, t, r, b)
        onScreensLaidOut?.invoke()
    }

    private fun updateInputs() {
        val currentRuntimeLayout = currentRuntimeLayout
        if (currentRuntimeLayout == null) {
            isGone = true
            return
        }

        isVisible = true
        val inputAlpha = currentRuntimeLayout.softInputOpacity / 100f

        val enableHapticFeedback = currentRuntimeLayout.isHapticFeedbackEnabled
        systemInputHandler?.let {
            getLayoutComponentView(LayoutComponent.DPAD)?.view?.setOnTouchListener(DpadInputHandler(it, enableHapticFeedback, touchVibrator))
            getLayoutComponentView(LayoutComponent.BUTTONS)?.view?.setOnTouchListener(ButtonsInputHandler(it, enableHapticFeedback, touchVibrator))
            getLayoutComponentView(LayoutComponent.BUTTON_L)?.view?.setOnTouchListener(SingleButtonInputHandler(it, Input.L, enableHapticFeedback, touchVibrator))
            getLayoutComponentView(LayoutComponent.BUTTON_R)?.view?.setOnTouchListener(SingleButtonInputHandler(it, Input.R, enableHapticFeedback, touchVibrator))
            getLayoutComponentView(LayoutComponent.BUTTON_SELECT)?.view?.setOnTouchListener(SingleButtonInputHandler(it, Input.SELECT, enableHapticFeedback, touchVibrator))
            getLayoutComponentView(LayoutComponent.BUTTON_START)?.view?.setOnTouchListener(SingleButtonInputHandler(it, Input.START, enableHapticFeedback, touchVibrator))
            getLayoutComponentView(LayoutComponent.BUTTON_HINGE)?.view?.setOnTouchListener(SingleButtonInputHandler(it, Input.HINGE, enableHapticFeedback, touchVibrator))
        }
        frontendInputHandler?.let {
            getLayoutComponentView(LayoutComponent.BUTTON_RESET)?.view?.setOnTouchListener(SingleButtonInputHandler(it, Input.RESET, enableHapticFeedback, touchVibrator))
            getLayoutComponentView(LayoutComponent.BUTTON_PAUSE)?.view?.setOnTouchListener(SingleButtonInputHandler(it, Input.PAUSE, enableHapticFeedback, touchVibrator))
            getLayoutComponentView(LayoutComponent.BUTTON_FAST_FORWARD_TOGGLE)?.view?.setOnTouchListener(SingleButtonInputHandler(it, Input.FAST_FORWARD, enableHapticFeedback, touchVibrator))
            getLayoutComponentView(LayoutComponent.BUTTON_MICROPHONE_TOGGLE)?.view?.setOnTouchListener(SingleButtonInputHandler(it, Input.MICROPHONE, enableHapticFeedback, touchVibrator))
            getLayoutComponentView(LayoutComponent.BUTTON_TOGGLE_SOFT_INPUT)?.view?.setOnTouchListener(SingleButtonInputHandler(it, Input.TOGGLE_SOFT_INPUT, enableHapticFeedback, touchVibrator))
            getLayoutComponentView(LayoutComponent.BUTTON_SWAP_SCREENS)?.view?.setOnTouchListener(SingleButtonInputHandler(it, Input.SWAP_SCREENS, enableHapticFeedback, touchVibrator))
            getLayoutComponentView(LayoutComponent.BUTTON_QUICK_SAVE)?.view?.setOnTouchListener(SingleButtonInputHandler(it, Input.QUICK_SAVE, enableHapticFeedback, touchVibrator))
            getLayoutComponentView(LayoutComponent.BUTTON_QUICK_LOAD)?.view?.setOnTouchListener(SingleButtonInputHandler(it, Input.QUICK_LOAD, enableHapticFeedback, touchVibrator))
            getLayoutComponentView(LayoutComponent.BUTTON_REWIND)?.view?.setOnTouchListener(SingleButtonInputHandler(it, Input.REWIND, enableHapticFeedback, touchVibrator))
        }

        getLayoutComponentViews().forEach {
            if (!it.component.isScreen()) {
                it.view.apply {
                    alpha = inputAlpha
                }
            }
        }

        updateScreenInputs()
    }

    private var touchscreen: TouchscreenInputHandler? = null

    /** Where the picture of the touch LCD is right now. A wide view goes on beside the view of the LCD. */
    var touchPicture: (() -> Rect?)? = null

    // Comes here when the contact began outside the LCD views. The DS has no position for it, so it
    // acts at the edge of the LCD, like a pen that has slid off.
    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        val component = if (areScreensSwapped) LayoutComponent.TOP_SCREEN else LayoutComponent.BOTTOM_SCREEN
        val lcd = getLayoutComponentView(component)
        val handler = touchscreen
        val picture = touchPicture?.invoke()
        if (lcd == null || handler == null || picture == null) return super.onTouchEvent(event)
        val rect = lcd.getRect()
        if (rect.contains(picture) && event.actionMasked == MotionEvent.ACTION_DOWN) return super.onTouchEvent(event)
        val local = MotionEvent.obtain(event)
        local.offsetLocation(-rect.x.toFloat(), -rect.y.toFloat())
        val used = handler.touch(lcd.view, local, picture.copy(x = picture.x - rect.x, y = picture.y - rect.y))
        local.recycle()
        return used || super.onTouchEvent(event)
    }

    fun releaseStylus() {
        pens?.cancel()
        touchscreen?.cancel()
    }

    override fun onDetachedFromWindow() {
        releaseStylus()
        super.onDetachedFromWindow()
    }

    private fun updateScreenInputs() {
        releaseStylus()
        val (touchScreenComponent, nonTouchScreenComponent) = if (areScreensSwapped) {
            LayoutComponent.TOP_SCREEN to LayoutComponent.BOTTOM_SCREEN
        } else {
            LayoutComponent.BOTTOM_SCREEN to LayoutComponent.TOP_SCREEN
        }
        systemInputHandler?.let {
            val settings = ThorSettings(context)
            touchscreen = TouchscreenInputHandler(it, settings.average, quarters)
            getLayoutComponentView(touchScreenComponent)?.view?.setOnTouchListener(touchscreen)
        }
        getLayoutComponentView(nonTouchScreenComponent)?.view?.setOnTouchListener { view, event ->
            areScreensSwapped && pens?.padTouch(view, event) == true
        }
    }

    private fun updateVisibility() {
        val currentConnectedControllersState = connectedControllersState
        var hiddenComponents = when(currentRuntimeLayout?.softInputBehaviour) {
            SoftInputBehaviour.ALWAYS_VISIBLE -> emptyList()
            SoftInputBehaviour.HIDE_SYSTEM_BUTTONS_WHEN_CONTROLLERS_CONNECTED, null -> {
                when(currentConnectedControllersState) {
                    ConnectedControllersState.NoControllers -> emptyList()
                    is ConnectedControllersState.ControllersConnected -> listOf(
                        LayoutComponent.BUTTONS,
                        LayoutComponent.DPAD,
                        LayoutComponent.BUTTON_L,
                        LayoutComponent.BUTTON_R,
                        LayoutComponent.BUTTON_START,
                        LayoutComponent.BUTTON_SELECT
                    )
                }
            }
            SoftInputBehaviour.HIDE_ALL_BUTTONS_ASSIGNED_TO_CONNECTED_CONTROLLERS -> when(currentConnectedControllersState) {
                ConnectedControllersState.NoControllers -> emptyList()
                is ConnectedControllersState.ControllersConnected -> {
                    LayoutComponent.entries.filter {
                        // The component can be hidden if all matching inputs are assigned to connected controllers
                        it.matchingInputs.all {
                            currentConnectedControllersState.assignedInputs.contains(it)
                        }
                    }
                }
            }
            SoftInputBehaviour.ALWAYS_INVISIBLE -> LayoutComponent.entries.toList()
        }

        if (!isSoftInputVisible) {
            // Hide everything except the soft input toggle button if it was not already hidden by the soft input behaviour logic
            hiddenComponents = if (hiddenComponents.contains(LayoutComponent.BUTTON_TOGGLE_SOFT_INPUT)) {
                LayoutComponent.entries.toList()
            } else {
                LayoutComponent.entries.toList().filter { it != LayoutComponent.BUTTON_TOGGLE_SOFT_INPUT}
            }
        }

        val visibleComponents = LayoutComponent.entries.filter { !hiddenComponents.contains(it) }

        hiddenComponents.forEach { component ->
            if (!component.isScreen()) {
                getLayoutComponentView(component)?.view?.isVisible = false
            }
        }
        visibleComponents.forEach { component ->
            if (!component.isScreen()) {
                getLayoutComponentView(component)?.view?.isVisible = true
            }
        }
    }
}