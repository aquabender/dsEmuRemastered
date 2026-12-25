package me.magnum.melonds.ui.emulator

import android.app.Activity
import android.graphics.Rect
import android.view.KeyEvent
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.ScrollView
import android.widget.Space
import me.magnum.melonds.profiles.TwinUi
import me.magnum.melonds.ui.emulator.render.ExternalPresentation

/** Keep the game surfaces in place and give the host all navigation, including on a reversed pair. */
internal class QuickMenu(
    private val activity: Activity,
    private val title: String,
    private val graphicsSummary: String,
    private val sections: List<Pair<String, List<Action>>>,
    private val finish: (() -> Unit) -> Unit,
) {
    class Action(
        var name: String,
        val cycle: (() -> String)? = null,
        val enabled: Boolean = true,
        val run: () -> Unit = {},
    )

    private val cover = FrameLayout(activity).apply {
        isClickable = true
        isFocusable = true
    }
    private var peer: ExternalPresentation? = null
    private var section = 0
    private var selected = 0
    private var columns = 3
    private val buttons = mutableListOf<View>()
    private var closed = false

    init {
        activity.addContentView(cover, ViewGroup.LayoutParams(-1, -1))
        cover.requestFocusFromTouch()
    }

    fun mount(lower: ExternalPresentation?) {
        peer?.setQuickMenu(null)
        peer = lower
        cover.removeAllViews()
        val ui = TwinUi(lower?.context ?: activity)
        with(ui) {
            val page = ScrollView(context).apply {
                isClickable = true
                setBackgroundColor(paper)
                isFillViewport = true
            }
            val content = column(16).apply { gravity = android.view.Gravity.CENTER_VERTICAL }
            page.addView(content)
            columns = if (context.resources.configuration.screenWidthDp < 380) 2 else 3
            with(content) {
                place(label(title, 19, ink, true).apply {
                    maxLines = 1
                    ellipsize = android.text.TextUtils.TruncateAt.END
                })
                place(row().apply {
                    sections.forEachIndexed { index, (name, _) ->
                        place(button(name, index == section) { switch(index) }.apply {
                            isFocusable = false
                        }, 1f)
                    }
                }, gap = 0)
                buttons.clear()
                val actions = sections[section].second
                val hasGraphics = actions.any { it.cycle != null }
                if (hasGraphics) {
                    place(label(graphicsSummary, 14, blue, true).apply { gravity = android.view.Gravity.CENTER })
                }
                actions.chunked(columns).forEach { items ->
                    place(row().apply {
                        items.forEach { item ->
                            val control = button(item.name) { choose(item) }.apply {
                                isFocusable = false
                                isEnabled = item.enabled
                                if (!item.enabled) alpha = .55f
                                minHeight = dp(62)
                                textSize = 17f
                            }
                            buttons.add(control)
                            place(control, 1f)
                        }
                        // A plain View would take all the free height.
                        repeat(columns - items.size) { place(Space(context), 1f) }
                    }, gap = 0)
                }
                if (hasGraphics) {
                    place(label("Tap a setting or press A to cycle. Save & play applies it to this game.", 13, soft))
                }
                place(label("L / R   Switch section     ·     A   Select     ·     B   Resume", 12, soft))
            }
            highlight(selected)
            if (lower == null) cover.addView(page) else lower.setQuickMenu(page)
        }
    }

    private fun highlight(index: Int) {
        selected = index.coerceIn(buttons.indices)
        buttons.forEachIndexed { i, v -> v.isSelected = i == selected }
        val button = buttons[selected]
        button.post { button.requestRectangleOnScreen(Rect(0, 0, button.width, button.height), true) }
    }

    private fun switch(index: Int) {
        section = (index + sections.size) % sections.size
        selected = 0
        mount(peer)
    }

    fun close() {
        closed = true
        peer?.setQuickMenu(null)
        peer = null
        (cover.parent as? ViewGroup)?.removeView(cover)
    }

    private fun choose(item: Action) {
        if (closed || !item.enabled) return
        if (item.cycle == null) {
            finish(item.run)
        } else {
            item.name = item.cycle.invoke()
            highlight(sections[section].second.indexOf(item))
            (buttons[selected] as android.widget.TextView).text = item.name
        }
    }

    fun resume() = choose(sections.first().second.first())

    fun onKey(code: Int) {
        when (code) {
            KeyEvent.KEYCODE_DPAD_LEFT -> highlight(selected - 1)
            KeyEvent.KEYCODE_DPAD_RIGHT -> highlight(selected + 1)
            KeyEvent.KEYCODE_DPAD_UP -> if (selected >= columns) highlight(selected - columns)
            KeyEvent.KEYCODE_DPAD_DOWN -> if (selected / columns < buttons.lastIndex / columns) highlight(selected + columns)
            KeyEvent.KEYCODE_BUTTON_R1 -> switch(section + 1)
            KeyEvent.KEYCODE_BUTTON_L1 -> switch(section - 1)
            KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_DPAD_CENTER, KeyEvent.KEYCODE_ENTER ->
                choose(sections[section].second[selected])
            KeyEvent.KEYCODE_BACK, KeyEvent.KEYCODE_BUTTON_B, KeyEvent.KEYCODE_ESCAPE -> resume()
        }
    }
}
