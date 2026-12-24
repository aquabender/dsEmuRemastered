package me.magnum.melonds.ui.emulator

import android.app.Activity
import android.app.Presentation
import android.graphics.Color
import android.view.Display
import android.view.Gravity
import android.view.WindowManager
import android.widget.TextView
import androidx.appcompat.app.AlertDialog
import me.magnum.melonds.impl.layout.Panel
import me.magnum.melonds.impl.layout.ThorSettings
import me.magnum.melonds.impl.layout.panel

/** The host owns all focus. Only temporary non-focusable labels go on candidate displays. */
class ThorIdentification(
    private val activity: Activity,
    private val settings: ThorSettings,
    private val done: () -> Unit,
) {
    private var dialog: AlertDialog? = null
    private val labels = mutableListOf<Presentation>()

    fun show(host: Panel, displays: List<Display>) {
        val symbols = listOf("●", "◆", "■", "★", "✚")
        val options = mutableListOf<String>()
        val assignments = mutableListOf<Pair<Panel, Panel>>()
        displays.forEachIndexed { index, display ->
            val peer = display.panel()
            val symbol = symbols.getOrNull(index) ?: "#${index+1}"
            try {
                val label = Presentation(activity, display)
                label.window?.addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE)
                label.setContentView(TextView(label.context).apply {
                    text = symbol
                    textSize = 100f
                    gravity = Gravity.CENTER
                    setTextColor(Color.CYAN)
                    setBackgroundColor(Color.rgb(9, 24, 46))
                })
                label.show()
                labels.add(label)
            } catch (_: WindowManager.InvalidDisplayException) {
                return@forEachIndexed
            } catch (_: WindowManager.BadTokenException) {
                return@forEachIndexed
            } catch (_: SecurityException) {
                return@forEachIndexed
            }
            options += "▲ This panel above $symbol  ${peer.name}"
            options += "$symbol  ${peer.name} above ▲ this panel"
            assignments += host to peer
            assignments += peer to host
        }
        options += "Single screen"
        dialog = AlertDialog.Builder(activity)
            .setTitle("▲  Which is upper?")
            .setItems(options.toTypedArray()) { _, index ->
                val pair = assignments.getOrNull(index)
                if (pair == null) settings.singleScreen() else settings.assign(pair.first, pair.second)
            }
            .setOnCancelListener { settings.singleScreen() }
            .setOnDismissListener {
                labels.forEach { it.dismiss() }
                labels.clear()
                done()
            }.show()
    }

    fun dismiss() = dialog?.dismiss()
}
