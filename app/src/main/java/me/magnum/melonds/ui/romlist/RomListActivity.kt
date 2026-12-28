package me.magnum.melonds.ui.romlist

import android.app.SearchManager
import android.content.Context
import android.content.Intent
import android.content.res.ColorStateList
import android.graphics.Typeface
import android.os.Build
import android.os.Bundle
import android.text.style.ForegroundColorSpan
import android.text.style.StyleSpan
import android.text.style.TypefaceSpan
import android.view.InputDevice
import android.view.KeyEvent
import android.view.Menu
import android.view.MenuItem
import android.view.MotionEvent
import android.widget.EditText
import android.widget.ProgressBar
import android.widget.TextView
import android.widget.Toast
import androidx.activity.viewModels
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import androidx.appcompat.app.AppCompatDelegate
import androidx.appcompat.widget.SearchView
import androidx.core.content.ContextCompat
import androidx.core.content.getSystemService
import androidx.core.graphics.drawable.RoundedBitmapDrawableFactory
import androidx.core.graphics.drawable.toBitmap
import androidx.core.splashscreen.SplashScreen.Companion.installSplashScreen
import androidx.core.text.buildSpannedString
import androidx.core.text.inSpans
import androidx.core.view.MenuItemCompat
import androidx.core.view.ViewCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.children
import androidx.fragment.app.commit
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.lifecycleScope
import androidx.lifecycle.repeatOnLifecycle
import dagger.hilt.android.AndroidEntryPoint
import io.noties.markwon.Markwon
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.launch
import me.magnum.melonds.R
import me.magnum.melonds.databinding.ActivityRomListBinding
import me.magnum.melonds.domain.model.ConsoleType
import me.magnum.melonds.domain.model.DownloadProgress
import me.magnum.melonds.domain.model.SortingMode
import me.magnum.melonds.domain.model.Version
import me.magnum.melonds.domain.model.appupdate.AppUpdate
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.profiles.TwinUi
import me.magnum.melonds.ui.common.rom.EmulatorLaunchValidatorDelegate
import me.magnum.melonds.ui.dsiwaremanager.DSiWareManagerActivity
import me.magnum.melonds.ui.emulator.EmulatorActivity
import me.magnum.melonds.ui.emulator.launchGame
import me.magnum.melonds.ui.emulator.launchOnPrimary
import me.magnum.melonds.ui.menu.Holes
import me.magnum.melonds.ui.settings.SettingsActivity
import javax.inject.Inject

@AndroidEntryPoint
class RomListActivity : AppCompatActivity() {
    companion object {
        private const val ROUTED = "twinleaf.library.routed"
        private const val FRAGMENT_LIBRARY = "LIBRARY"
        private const val FRAGMENT_NO_ROM_DIRECTORIES = "NO_ROM_DIRECTORY"
    }

    @Inject lateinit var markwon: Markwon
    private val viewModel: RomListViewModel by viewModels()
    private val updatesViewModel: UpdatesViewModel by viewModels()
    private lateinit var emulatorLauncherValidatorDelegate: EmulatorLaunchValidatorDelegate
    private lateinit var ui: TwinUi

    private var downloadProgressDialog: AlertDialog? = null

    override fun attachBaseContext(newBase: Context) {
        // What Android draws here, such as the search field and the questions, has to fit the look of the rest.
        delegate.localNightMode = if (TwinUi(newBase).dark) AppCompatDelegate.MODE_NIGHT_YES else AppCompatDelegate.MODE_NIGHT_NO
        super.attachBaseContext(newBase)
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        installSplashScreen()
        super.onCreate(savedInstanceState)
        if (savedInstanceState == null && !intent.getBooleanExtra(ROUTED, false)) {
            val upper = Intent(this, RomListActivity::class.java).putExtra(ROUTED, true)
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_MULTIPLE_TASK)
            if (launchOnPrimary(upper, library = true)) {
                finish()
                return
            }
        }
        WindowCompat.enableEdgeToEdge(window)
        val binding = ActivityRomListBinding.inflate(layoutInflater)
        setContentView(binding.root)
        setSupportActionBar(binding.toolbar)
        ui = TwinUi(this)
        dress(binding)

        emulatorLauncherValidatorDelegate = EmulatorLaunchValidatorDelegate(this, object : EmulatorLaunchValidatorDelegate.Callback {
            override fun onRomValidated(rom: Rom) {
                val intent = EmulatorActivity.getRomEmulatorActivityIntent(this@RomListActivity, rom, viewModel.libraryStart)
                launchGame(intent)
            }

            override fun onFirmwareValidated(consoleType: ConsoleType) {
                val intent = EmulatorActivity.getFirmwareEmulatorActivityIntent(this@RomListActivity, consoleType)
                launchGame(intent)
            }

            override fun onValidationAborted() {
                // Do nothing
            }
        })

        lifecycleScope.launch {
            repeatOnLifecycle(Lifecycle.State.STARTED) {
                viewModel.hasSearchDirectories.collectLatest { hasDirectories ->
                    if (hasDirectories) {
                        addLibraryFragment()
                    } else {
                        addNoSearchDirectoriesFragment()
                    }
                }
            }
        }

        lifecycleScope.launch {
            repeatOnLifecycle(Lifecycle.State.STARTED) {
                viewModel.invalidDirectoryAccessEvent.collectLatest {
                    showInvalidDirectoryAccessDialog()
                }
            }
        }

        lifecycleScope.launch {
            repeatOnLifecycle(Lifecycle.State.STARTED) {
                updatesViewModel.appUpdate.collectLatest {
                    when (it.type) {
                        AppUpdate.Type.PRODUCTION -> showProdUpdateAvailableDialog(it)
                        AppUpdate.Type.NIGHTLY -> showNightlyUpdateAvailableDialog(it)
                    }
                }
            }
        }
        lifecycleScope.launch {
            repeatOnLifecycle(Lifecycle.State.STARTED) {
                updatesViewModel.updateDownloadProgressEvent.collectLatest {
                    onDownloadProgressUpdated(it)
                }
            }
        }
    }

    override fun onResume() {
        super.onResume()
        // A game can have changed the look meanwhile.
        if (TwinUi(this).dark != ui.dark) recreate()
    }

    /** Gives this screen the look of the tabs. */
    private fun dress(binding: ActivityRomListBinding) {
        // Android remembers this for the next start. By itself, it would go by the look of the system.
        if (Build.VERSION.SDK_INT >= 31) splashScreen.setSplashScreenTheme(if (ui.dark) R.style.SplashTheme_Dark else R.style.SplashTheme_Light)
        binding.root.setBackgroundColor(ui.paper)
        binding.toolbar.background = ui.bar()
        binding.layoutHoles.addView(Holes(ui))
        val leaf = requireNotNull(ContextCompat.getDrawable(this, R.drawable.ic_twinleaf)).toBitmap(ui.dp(36), ui.dp(36))
        binding.toolbar.logo = RoundedBitmapDrawableFactory.create(resources, leaf).apply { cornerRadius = ui.dp(9f) }
        binding.toolbar.titleMarginStart = ui.dp(12)
        // On a device with a touchscreen, the pad could not get to the buttons there otherwise.
        binding.toolbar.touchscreenBlocksFocus = false
        supportActionBar?.title = buildSpannedString {
            inSpans(TypefaceSpan("sans-serif-black"), StyleSpan(Typeface.ITALIC), ForegroundColorSpan(ui.blue)) {
                // The slanted last letter needs a little room.
                append(getString(R.string.app_name) + " ")
            }
        }
        WindowCompat.getInsetsController(window, binding.root).apply {
            isAppearanceLightStatusBars = !ui.dark
            isAppearanceLightNavigationBars = !ui.dark
        }
        ViewCompat.setOnApplyWindowInsetsListener(binding.root) { view, windowInsets ->
            val insets = windowInsets.getInsets(
                WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout() or WindowInsetsCompat.Type.ime())
            view.setPadding(insets.left, insets.top, insets.right, insets.bottom)
            WindowInsetsCompat.CONSUMED
        }
    }

    override fun onCreateOptionsMenu(menu: Menu): Boolean {
        menuInflater.inflate(R.menu.rom_list_menu, menu)
        menu.children.forEach { MenuItemCompat.setIconTintList(it, ColorStateList.valueOf(ui.ink)) }
        menu.add(if (ui.dark) "Light theme" else "OLED dark theme").setOnMenuItemClickListener {
            ui.toggleTheme()
            recreate()
            true
        }

        val searchItem =  menu.findItem(R.id.action_search_roms)
        getSystemService<SearchManager>()?.let { searchManager ->
            val searchView = searchItem.actionView as SearchView
            searchView.apply {
                queryHint = getString(R.string.hint_search_roms)
                setSearchableInfo(searchManager.getSearchableInfo(componentName))
                setOnQueryTextListener(object : SearchView.OnQueryTextListener {
                    override fun onQueryTextSubmit(query: String?): Boolean {
                        return true
                    }

                    override fun onQueryTextChange(newText: String?): Boolean {
                        viewModel.setRomSearchQuery(newText)
                        return true
                    }
                })
            }
        }

        // Fix for action items not appearing after closing the search view
        searchItem.setOnActionExpandListener(object : MenuItem.OnActionExpandListener {
            override fun onMenuItemActionExpand(item: MenuItem): Boolean {
                return true
            }

            override fun onMenuItemActionCollapse(item: MenuItem): Boolean {
                invalidateMenu()
                return true
            }
        })

        return true
    }

    private val library get() = supportFragmentManager.findFragmentByTag(FRAGMENT_LIBRARY) as? LibraryFragment

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) library?.onFront()
    }

    override fun dispatchKeyEvent(event: KeyEvent) =
        currentFocus !is EditText && library?.onKey(event) == true || super.dispatchKeyEvent(event)

    override fun dispatchGenericMotionEvent(event: MotionEvent) =
        event.isFromSource(InputDevice.SOURCE_CLASS_JOYSTICK) && library?.onMotion(event) == true || super.dispatchGenericMotionEvent(event)

    private fun sort(mode: SortingMode) {
        viewModel.setRomSorting(mode)
        library?.onSorted()
    }

    override fun onOptionsItemSelected(item: MenuItem): Boolean {
        when (item.itemId) {
            R.id.action_sort_alphabetically -> {
                sort(SortingMode.ALPHABETICALLY)
                return true
            }
            R.id.action_sort_recent -> {
                sort(SortingMode.RECENTLY_PLAYED)
                return true
            }
            R.id.action_boot_firmware_ds -> {
                launchFirmware(ConsoleType.DS)
                return true
            }
            R.id.action_boot_firmware_dsi -> {
                launchFirmware(ConsoleType.DSi)
                return true
            }
            R.id.action_dsiware_manager -> {
                val intent = Intent(this, DSiWareManagerActivity::class.java)
                startActivity(intent)
                return true
            }
            R.id.action_rom_list_refresh -> {
                viewModel.refreshRoms()
                return true
            }
            R.id.action_settings -> {
                val intent = Intent(this, SettingsActivity::class.java)
                startActivity(intent)
                return true
            }
        }
        return false
    }

    private fun addNoSearchDirectoriesFragment() {
        var noRomDirectoriesFragment = supportFragmentManager.findFragmentByTag(FRAGMENT_NO_ROM_DIRECTORIES) as NoRomSearchDirectoriesFragment?
        if (noRomDirectoriesFragment == null) {
            noRomDirectoriesFragment = NoRomSearchDirectoriesFragment.newInstance()
            supportFragmentManager.commit {
                replace(R.id.layout_main, noRomDirectoriesFragment, FRAGMENT_NO_ROM_DIRECTORIES)
            }
        }
    }

    private fun addLibraryFragment() {
        if (library == null) supportFragmentManager.commit {
            replace(R.id.layout_main, LibraryFragment(), FRAGMENT_LIBRARY)
        }
    }

    private fun showProdUpdateAvailableDialog(update: AppUpdate) {
        val message = markwon.toMarkdown(update.description)

        AlertDialog.Builder(this)
            .setTitle(getString(R.string.update_available, getReadableVersionString(update.newVersion)))
            .setMessage(message)
            .setPositiveButton(R.string.update) { _, _ ->
                startUpdateDownload(update)
            }
            .setNegativeButton(R.string.cancel, null)
            .setNeutralButton(R.string.skip_update) { _, _ ->
                updatesViewModel.skipUpdate(update)
            }
            .show()
    }

    private fun showNightlyUpdateAvailableDialog(update: AppUpdate) {
        AlertDialog.Builder(this)
            .setTitle(getString(R.string.nightly_update_available))
            .setMessage(getString(R.string.nightly_update_available_message))
            .setPositiveButton(R.string.update) { _, _ ->
                startUpdateDownload(update)
            }
            .setNegativeButton(R.string.remind_later_update) { _, _ ->
                updatesViewModel.skipUpdate(update)
            }
            .show()
    }

    private fun startUpdateDownload(update: AppUpdate) {
        downloadProgressDialog?.dismiss()
        downloadProgressDialog = AlertDialog.Builder(this)
            .setTitle(R.string.downloading_update)
            .setView(R.layout.dialog_layout_update_download_progress)
            .setPositiveButton(R.string.move_to_background) { _, _ ->
                downloadProgressDialog = null
            }
            .setCancelable(false)
            .show()

        updatesViewModel.downloadUpdate(update)
    }

    private fun onDownloadProgressUpdated(downloadProgress: DownloadProgress) {
        downloadProgressDialog?.let {
            when (downloadProgress) {
                is DownloadProgress.DownloadUpdate -> {
                    val progressBar = it.findViewById<ProgressBar>(R.id.progress_bar_download_progress)!!
                    val progressText = it.findViewById<TextView>(R.id.text_download_progress)!!

                    val progress = (downloadProgress.downloadedBytes.toDouble() / downloadProgress.totalSize) * 100
                    val downloadedMb = (downloadProgress.downloadedBytes.toDouble() / 1024 / 1024)
                    val totalMb = (downloadProgress.totalSize.toDouble() / 1024 / 1024)

                    progressBar.apply {
                        isIndeterminate = false
                        this.progress = progress.toInt()
                    }

                    progressText.text = getString(R.string.download_progress_sizes, downloadedMb, totalMb)
                }
                is DownloadProgress.DownloadComplete -> {
                    it.dismiss()
                    downloadProgressDialog = null
                }
                is DownloadProgress.DownloadFailed -> {
                    it.dismiss()
                    downloadProgressDialog = null
                    Toast.makeText(this, R.string.update_download_failed, Toast.LENGTH_LONG).show()
                }
            }
        }
    }

    private fun getReadableVersionString(version: Version): String {
        val typeString = when(version.type) {
            Version.ReleaseType.ALPHA -> getString(R.string.version_alpha)
            Version.ReleaseType.BETA -> getString(R.string.version_beta)
            Version.ReleaseType.FINAL -> ""
            Version.ReleaseType.NIGHTLY -> return getString(R.string.version_nightly)
        }
        return "$typeString${if (typeString.isEmpty()) "" else " "}${version.major}.${version.minor}.${version.patch}"
    }

    /** [start] is a state of the game, or [EmulatorActivity.START_OVER]. Without it the game goes on where it was left. */
    fun play(rom: Rom, start: Int?) {
        viewModel.libraryStart = start
        emulatorLauncherValidatorDelegate.validateRom(rom)
    }

    private fun launchFirmware(consoleType: ConsoleType) {
        emulatorLauncherValidatorDelegate.validateFirmware(consoleType)
    }

    private fun showInvalidDirectoryAccessDialog() {
        AlertDialog.Builder(this)
            .setTitle(R.string.error_invalid_directory)
            .setMessage(R.string.error_invalid_directory_description)
            .setPositiveButton(R.string.ok, null)
            .setCancelable(true)
            .show()
    }
}