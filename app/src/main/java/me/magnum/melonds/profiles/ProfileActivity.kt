package me.magnum.melonds.profiles

import android.content.Context
import android.content.Intent
import android.graphics.Canvas
import android.graphics.Paint
import android.os.Bundle
import android.view.Gravity
import android.view.InputDevice
import android.view.MotionEvent
import android.view.View
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.SeekBar
import android.widget.TextView
import android.widget.Toast
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import androidx.lifecycle.lifecycleScope
import dagger.hilt.android.AndroidEntryPoint
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import kotlinx.serialization.json.Json
import me.magnum.melonds.packs.PackRef
import me.magnum.melonds.packs.PackStore
import javax.inject.Inject

@AndroidEntryPoint
class ProfileActivity : AppCompatActivity() {
    companion object {
        fun intent(context: Context, game: GameIdentity, title: String) =
            Intent(context, ProfileActivity::class.java)
                .putExtra("identity", Json.encodeToString(GameKey.serializer(), game.key))
                .putExtra("widescreen", game.widescreen?.best ?: 0)
                .putExtra("version", game.version)
                .putExtra("gameName", title)
    }

    @Inject lateinit var store: ProfileStore
    @Inject lateinit var packs: PackStore
    private val ui by lazy { TwinUi(this) }
    private val key by lazy { Json.decodeFromString(GameKey.serializer(), requireNotNull(intent.getStringExtra("identity"))) }
    private val widescreen by lazy { intent.getIntExtra("widescreen", 0) }
    private val widescreenChoices by lazy {
        if (key == HorizonCamera.game) listOf(0) else Widescreen.choices(widescreen, supportsScaled3D())
    }
    private lateinit var draft: GameProfile
    private val captions = mutableMapOf<Field, TextView>()
    private lateinit var preview: View
    private lateinit var info: TextView
    private lateinit var packRow: TextView
    private lateinit var packRemove: View
    private var importing = false
    private var x = 0f
    private var y = 0f

    private val load = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) lifecycleScope.launch {
            runCatching {
                withContext(Dispatchers.IO) {
                    val bytes = ByteArray(16385)
                    var count = 0
                    requireNotNull(contentResolver.openInputStream(uri)).use { input ->
                        while (count < bytes.size) {
                            val n = input.read(bytes, count, bytes.size - count)
                            if (n < 0) break
                            count += n
                        }
                    }
                    require(count < bytes.size) { "Profile exceeds 16 KiB" }
                    GameProfile.decode(bytes.decodeToString(0, count, throwOnInvalidSequence = true), key)
                }
            }.onSuccess {
                draft = it
                update()
                message("Exact match. Review the settings and choose Save.")
            }.onFailure { message("Import refused: ${it.message?.take(100)}") }
        }
    }
    private val export = registerForActivityResult(ActivityResultContracts.CreateDocument("application/json")) { uri ->
        if (uri != null) lifecycleScope.launch {
            runCatching {
                val bytes = draft.encode().encodeToByteArray()
                withContext(Dispatchers.IO) {
                    requireNotNull(contentResolver.openOutputStream(uri, "wt")).use { it.write(bytes) }
                }
            }.onSuccess { message("Profile exported") }.onFailure { message("Export failed: ${it.message}") }
        }
    }

    private val loadPack = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null && !importing) lifecycleScope.launch {
            importing = true
            update()
            try {
                val pack = withContext(Dispatchers.IO) {
                    val job = currentCoroutineContext()
                    requireNotNull(contentResolver.openInputStream(uri)) { "Cannot open this file" }
                        .use { packs.install(it, key) { job.ensureActive() } }
                }
                draft = draft.copy(assetPackId = pack.manifest.id)
                message("${pack.manifest.name} is installed. Choose Save to use it.")
            } catch (cancel: CancellationException) {
                throw cancel
            } catch (error: Exception) {
                message("Import refused: ${error.message?.take(100)}")
            }
            importing = false
            update()
        }
    }

    private fun message(value: String) = Toast.makeText(this, value, Toast.LENGTH_LONG).show()

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        supportActionBar?.hide()
        draft = runCatching {
            state?.getString("draft")?.let { GameProfile.decode(it, key) } ?: store.read(this, key)
        }.getOrNull() ?: GameProfile.empty(key)
        with(ui) {
            val root = column(8).apply { setBackgroundColor(paper) }
            ViewCompat.setOnApplyWindowInsetsListener(root) { v, insets ->
                val safe = insets.getInsets(WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout())
                v.setPadding(safe.left + dp(8), safe.top + dp(6), safe.right + dp(8), safe.bottom + dp(6))
                insets
            }
            root.place(row().apply {
                place(button("Back") { finish() })
                place(label(intent.getStringExtra("gameName") ?: "Game profile", 18, ink, true).apply { maxLines = 1 }, 1f)
                place(button("Save", true) {
                    runCatching { store.save(this@ProfileActivity, key, draft) }
                        .onSuccess { setResult(RESULT_OK); finish() }
                        .onFailure { message(it.message ?: "Check settings") }
                })
            })
            val fields = column()
            info = label("", 13, soft)
            fields.place(info)
            fields.place(button("Touch Focus + stick steering") {
                draft = draft.copy(overrides = draft.overrides + mapOf("layout" to 1, "steering" to 1))
                update()
            })
            preview = object : View(this@ProfileActivity) {
                val pen = Paint(Paint.ANTI_ALIAS_FLAG)
                override fun onDraw(c: Canvas) {
                    val scale = minOf(width / 256f, height / 192f)
                    c.translate((width - 256 * scale) / 2, 0f)
                    c.scale(scale, scale)
                    pen.color = card
                    c.drawRoundRect(0f, 0f, 256f, 192f, 12f, 12f, pen)
                    val point = Steering.project(draft, x, y)
                    pen.color = soft
                    pen.style = Paint.Style.STROKE
                    c.drawCircle(draft[Field.centerX].toFloat(), draft[Field.centerY].toFloat(), draft[Field.radius].toFloat(), pen)
                    pen.style = Paint.Style.FILL
                    pen.color = blue
                    c.drawCircle(point.x.toFloat(), point.y.toFloat(), 5f, pen)
                    pen.textSize = 13f
                    c.drawText("${point.x}, ${point.y}", 10f, 20f, pen)
                }
            }
            val previewBox = column().apply {
                addView(preview, -1, dp(138))
                place(label("Left stick preview", 13, soft).apply { gravity = Gravity.CENTER })
            }
            Field.entries.forEach { field ->
                val caption = button("") { edit(field) }.apply { gravity = Gravity.START or Gravity.CENTER_VERTICAL }
                if (field == Field.scale3d && !supportsScaled3D() || field == Field.widescreen && widescreenChoices.size == 1) {
                    caption.isEnabled = false
                    caption.alpha = .65f
                }
                captions[field] = caption
                fields.place(row().apply {
                    place(caption, 1f)
                    place(button("Reset") {
                        draft = draft.copy(overrides = draft.overrides - field.name)
                        update()
                    })
                }, gap = 0)
            }
            packRow = button("") { choosePack() }.apply { gravity = Gravity.START or Gravity.CENTER_VERTICAL }
            packRemove = button("Remove") { removePack() }
            fields.place(row().apply {
                place(packRow, 1f)
                place(packRemove)
            }, gap = 0)
            fields.place(row().apply {
                place(button("Import profile") { load.launch(arrayOf("*/*")) }, 1f)
                place(button("Export profile") { export.launch("Twinleaf-${key.sha256.take(10)}.json") }, 1f)
            })
            fields.place(button("Reset overrides") { draft = draft.copy(overrides = emptyMap()); update() })
            fields.place(button("Remove game profile") {
                AlertDialog.Builder(this@ProfileActivity).setMessage("Restore defaults for only this ROM?")
                    .setNegativeButton("Cancel", null).setPositiveButton("Remove") { _, _ ->
                        store.save(this@ProfileActivity, key, null)
                        setResult(RESULT_OK)
                        finish()
                    }.show()
            })
            val scroll = ScrollView(this@ProfileActivity).apply { addView(fields) }
            if (resources.configuration.screenWidthDp >= 600) {
                root.place(row().apply {
                    place(previewBox, 1f)
                    place(scroll, 2f)
                }, 1f)
            } else {
                fields.addView(previewBox, 2)
                root.place(scroll, 1f)
            }
            setContentView(root)
            update()
        }
    }

    private fun update() {
        info.text = "GAME PROFILE   ·   ${key.code}   /   Rev ${key.revision}   /   ${key.sha256.take(10)}" +
            (if (HorizonCamera.enabled(draft)) "\nPrism Horizon · 16:9 gameplay · 4:3 menus" else "") +
            (if (draft.cameraRule?.let { it != HorizonCamera.ID } == true || draft.patchId != null)
                "\nUnrecognized camera and patch IDs stay inactive." else "")
        updatePack()
        captions.forEach { (field, view) ->
            val origin = when (field.name) {
                in draft.overrides -> "override"
                in draft.values -> "profile"
                else -> "default"
            }
            if (field == Field.scale3d && !view.isEnabled) {
                view.text = "3D resolution · 1× software\nOpenGL ES 3.1 required"
                return@forEach
            }
            if (field == Field.widescreen && !view.isEnabled) {
                view.text = "Widescreen   ·   Original 4:3\n" + if (key == HorizonCamera.game)
                    "This test scene uses Camera in Graphics" else "No patch for this version (${intent.getStringExtra("version")})"
                return@forEach
            }
            val note = if (field == Field.widescreen && widescreen == 0 && value(field) != Widescreen.ANY_GAME)
                "   ·   no patch for this version (${intent.getStringExtra("version")})" else ""
            view.text = "${field.title}   ·   ${field.describe(value(field))}\n$origin$note"
        }
        preview.invalidate()
    }

    private fun updatePack() {
        val pack = packs.installed(key).find { it.manifest.id == draft.assetPackId }?.manifest
        packRow.text = when {
            importing -> "HD pack\nChecking and copying images…"
            !supportsScaled3D() -> "HD pack   ·   Original art\nOpenGL ES 3.1 required"
            pack != null -> "HD pack   ·   ${pack.name}\n" + listOfNotNull(
                pack.textures.size.takeIf { it > 0 }?.let { "$it textures" },
                pack.fonts.sumOf { it.glyphs.size }.takeIf { it > 0 }?.let { "$it letters" },
                pack.author.ifBlank { null }?.let { "by $it" },
            ).joinToString("   ·   ")
            draft.assetPackId != null -> "HD pack   ·   ${draft.assetPackId}\nNot installed. The game keeps its original art."
            else -> "HD pack   ·   Original art\nChoose or import a pack made for this game"
        }
        packRow.isEnabled = !importing && supportsScaled3D()
        packRow.alpha = if (packRow.isEnabled) 1f else .65f
        packRemove.isEnabled = pack != null && !importing
        packRemove.alpha = if (packRemove.isEnabled) 1f else .4f
    }

    private fun choosePack() {
        val choices = packs.installed(key).map { it.manifest }
        AlertDialog.Builder(this).setTitle("HD pack")
            .setSingleChoiceItems((listOf("Original art") + choices.map { it.name }).toTypedArray(),
                choices.indexOfFirst { it.id == draft.assetPackId } + 1) { dialog, index ->
                draft = draft.copy(assetPackId = choices.getOrNull(index - 1)?.id)
                update()
                dialog.dismiss()
            }
            .setPositiveButton("Import zip") { _, _ -> loadPack.launch(arrayOf("*/*")) }
            .setNegativeButton("Cancel", null).show()
    }

    private fun removePack() {
        val pack = packs.installed(key).find { it.manifest.id == draft.assetPackId } ?: return
        AlertDialog.Builder(this).setMessage("Delete ${pack.manifest.name} from this device?")
            .setNegativeButton("Cancel", null).setPositiveButton("Delete") { _, _ ->
                packs.remove(PackRef(key, pack.manifest.id))
                draft = draft.copy(assetPackId = null)
                update()
            }.show()
    }

    private fun value(field: Field) =
        if (field == Field.widescreen) Widescreen.effective(draft[field], widescreen, supportsScaled3D()) else draft[field]

    private fun edit(field: Field) {
        fun change(value: Int) {
            draft = draft.copy(overrides = draft.overrides + (field.name to value))
            update()
        }
        val dialog = AlertDialog.Builder(this).setTitle(field.title)
        if (field.labels.isNotEmpty()) {
            val values = if (field == Field.widescreen) widescreenChoices else field.range.toList()
            dialog.setSingleChoiceItems(values.map(field::describe).toTypedArray(), values.indexOf(value(field))) { d, index ->
                change(values[index])
                d.dismiss()
            }
        } else {
            val slider = SeekBar(this).apply {
                max = field.range.last - field.range.first
                progress = draft[field] - field.range.first
            }
            val label = ui.label(draft[field].toString(), 18, ui.blue, true)
            slider.setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                override fun onProgressChanged(bar: SeekBar, progress: Int, user: Boolean) {
                    label.text = (progress + field.range.first).toString()
                }
                override fun onStartTrackingTouch(bar: SeekBar) {}
                override fun onStopTrackingTouch(bar: SeekBar) {}
            })
            dialog.setView(ui.column(18).apply { addView(label); addView(slider) })
                .setPositiveButton("Apply") { _, _ -> change(slider.progress + field.range.first) }
        }
        dialog.setNegativeButton("Cancel", null).show()
    }

    override fun dispatchGenericMotionEvent(event: MotionEvent): Boolean {
        if (event.isFromSource(InputDevice.SOURCE_CLASS_JOYSTICK) && ::preview.isInitialized) {
            x = event.getAxisValue(MotionEvent.AXIS_X)
            y = event.getAxisValue(MotionEvent.AXIS_Y)
            preview.invalidate()
            if (x != 0f || y != 0f) return true
        }
        return super.dispatchGenericMotionEvent(event)
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        runCatching { outState.putString("draft", draft.encode()) }
    }
}
