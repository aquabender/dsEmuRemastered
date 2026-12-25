package me.magnum.melonds.ui.emulator

import android.content.Context
import android.content.Intent
import android.content.res.Configuration
import android.hardware.display.DisplayManager
import android.hardware.input.InputManager
import android.os.Bundle
import android.os.Handler
import android.view.Display
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.Window
import android.view.WindowManager
import android.widget.Toast
import androidx.activity.OnBackPressedCallback
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.mutableStateOf
import androidx.constraintlayout.widget.ConstraintLayout
import androidx.core.content.ContextCompat
import androidx.core.content.getSystemService
import androidx.core.os.ConfigurationCompat
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import androidx.core.view.isGone
import androidx.core.view.isInvisible
import androidx.core.view.isVisible
import androidx.core.view.updateLayoutParams
import androidx.lifecycle.DEFAULT_ARGS_KEY
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.lifecycleScope
import androidx.lifecycle.repeatOnLifecycle
import androidx.lifecycle.viewmodel.MutableCreationExtras
import androidx.recyclerview.widget.DividerItemDecoration
import androidx.recyclerview.widget.LinearLayoutManager
import androidx.recyclerview.widget.RecyclerView
import androidx.window.layout.FoldingFeature
import androidx.window.layout.WindowInfoTracker
import com.squareup.picasso.Picasso
import dagger.hilt.android.AndroidEntryPoint
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.flow.filterIsInstance
import kotlinx.coroutines.launch
import me.magnum.melonds.MelonEmulator
import me.magnum.melonds.profiles.Field
import me.magnum.melonds.profiles.GameKey
import me.magnum.melonds.profiles.GameProfile
import me.magnum.melonds.profiles.GameIdentity
import me.magnum.melonds.profiles.GraphicsChoice
import me.magnum.melonds.profiles.HorizonCamera
import me.magnum.melonds.profiles.supportsScaled3D
import me.magnum.melonds.packs.PackStore
import me.magnum.melonds.profiles.ProfileActivity
import me.magnum.melonds.profiles.ProfileStore
import me.magnum.melonds.profiles.Widescreen
import kotlinx.coroutines.CancellationException
import me.magnum.melonds.R
import me.magnum.melonds.common.PermissionHandler
import me.magnum.melonds.databinding.ActivityEmulatorBinding
import me.magnum.melonds.domain.model.ConsoleType
import me.magnum.melonds.domain.model.ControllerConfiguration
import me.magnum.melonds.domain.model.FpsCounterPosition
import me.magnum.melonds.domain.model.Rect
import me.magnum.melonds.domain.model.RuntimeBackground
import me.magnum.melonds.domain.model.SaveStateSlot
import me.magnum.melonds.domain.model.layout.Insets
import me.magnum.melonds.domain.model.layout.LayoutComponent
import me.magnum.melonds.domain.model.layout.ScreenFold
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.domain.model.ui.Orientation
import me.magnum.melonds.extensions.insetsControllerCompat
import me.magnum.melonds.extensions.setLayoutOrientation
import me.magnum.melonds.impl.emulator.LifecycleOwnerProvider
import me.magnum.melonds.impl.layout.DeviceLayoutDisplayMapper
import me.magnum.melonds.impl.layout.SecondaryDisplaySelector
import me.magnum.melonds.impl.layout.ThorSettings
import me.magnum.melonds.impl.layout.panel
import me.magnum.melonds.impl.system.AppForegroundStateObserver
import me.magnum.melonds.parcelables.RomInfoParcelable
import me.magnum.melonds.parcelables.RomParcelable
import me.magnum.melonds.ui.cheats.CheatsActivity
import me.magnum.melonds.ui.common.rom.EmulatorLaunchValidatorDelegate
import me.magnum.melonds.ui.emulator.component.EmulatorOverlayTracker
import me.magnum.melonds.ui.emulator.input.ConnectedControllerManager
import me.magnum.melonds.ui.emulator.input.EmulatorRumbleManager
import me.magnum.melonds.ui.emulator.input.FrontendInputHandler
import me.magnum.melonds.ui.emulator.input.INativeInputListener
import me.magnum.melonds.ui.emulator.input.InputProcessor
import me.magnum.melonds.ui.emulator.input.MelonTouchHandler
import me.magnum.melonds.ui.emulator.model.EmulatorOverlay
import me.magnum.melonds.ui.emulator.model.EmulatorState
import me.magnum.melonds.ui.emulator.model.EmulatorUiEvent
import me.magnum.melonds.ui.emulator.model.LaunchArgs
import me.magnum.melonds.ui.emulator.model.PauseMenu
import me.magnum.melonds.ui.emulator.model.RAEventUi
import me.magnum.melonds.ui.emulator.model.RumbleEvent
import me.magnum.melonds.ui.emulator.model.RuntimeInputLayoutConfiguration
import me.magnum.melonds.ui.emulator.model.ToastEvent
import me.magnum.melonds.ui.emulator.render.ChoreographerFrameRenderer
import me.magnum.melonds.ui.emulator.render.ChoreographerFrameRendererFactory
import me.magnum.melonds.ui.emulator.render.ExternalPresentation
import me.magnum.melonds.ui.emulator.render.FrameRenderCoordinator
import me.magnum.melonds.ui.emulator.rewind.EdgeSpacingDecorator
import me.magnum.melonds.ui.emulator.rewind.RewindSaveStateAdapter
import me.magnum.melonds.ui.emulator.rewind.model.RewindWindow
import me.magnum.melonds.ui.emulator.rom.SaveStateAdapter
import me.magnum.melonds.ui.emulator.ui.AchievementListDialog
import me.magnum.melonds.ui.emulator.ui.AchievementUpdatesUi
import me.magnum.melonds.ui.emulator.ui.PendingSubmissionsDialog
import me.magnum.melonds.ui.layouteditor.model.LayoutTarget
import me.magnum.melonds.ui.settings.SettingsActivity
import me.magnum.melonds.ui.theme.MelonTheme
import java.text.SimpleDateFormat
import javax.inject.Inject

@AndroidEntryPoint
class EmulatorActivity : AppCompatActivity() {
    companion object {
        const val KEY_ROM = "rom"
        const val KEY_PATH = "PATH"
        const val KEY_URI = "uri"
        const val KEY_BOOT_FIRMWARE_CONSOLE = "boot_firmware_console"
        const val KEY_BOOT_FIRMWARE_ONLY = "boot_firmware_only"

        fun getRomEmulatorActivityIntent(context: Context, rom: Rom): Intent {
            return Intent(context, EmulatorActivity::class.java).apply {
                putExtra(KEY_ROM, RomParcelable(rom))
            }
        }

        fun getFirmwareEmulatorActivityIntent(context: Context, consoleType: ConsoleType): Intent {
            return Intent(context, EmulatorActivity::class.java).apply {
                putExtra(KEY_BOOT_FIRMWARE_ONLY, true)
                putExtra(KEY_BOOT_FIRMWARE_CONSOLE, consoleType.ordinal)
            }
        }
    }

    private lateinit var binding: ActivityEmulatorBinding
    private val viewModel: EmulatorViewModel by viewModels(
        extrasProducer = {
            val extras = MutableCreationExtras(defaultViewModelCreationExtras)
            // Inject intent data into view-model creation extras to make it accessible through the SavedStateHandle
            intent.data?.let { dataUri ->
                val existingExtras = extras[DEFAULT_ARGS_KEY]?.let { Bundle(it) } ?: Bundle()
                existingExtras.putString(KEY_URI, dataUri.toString())
                extras[DEFAULT_ARGS_KEY] = existingExtras
            }
            extras
        }
    )

    @Inject
    lateinit var secondaryDisplaySelector: SecondaryDisplaySelector

    @Inject
    lateinit var deviceLayoutDisplayMapper: DeviceLayoutDisplayMapper

    @Inject
    lateinit var picasso: Picasso

    @Inject
    lateinit var permissionHandler: PermissionHandler

    @Inject
    lateinit var lifecycleOwnerProvider: LifecycleOwnerProvider

    @Inject
    lateinit var appForegroundStateObserver: AppForegroundStateObserver

    private var presentation: ExternalPresentation? = null

    private lateinit var handler: Handler
    private val displayListener = object : DisplayManager.DisplayListener {

        override fun onDisplayAdded(displayId: Int) {
            runOnUiThread {
                updateDisplays()
            }
        }

        override fun onDisplayRemoved(displayId: Int) {
            runOnUiThread {
                updateDisplays()
            }
        }

        override fun onDisplayChanged(displayId: Int) {
            updateDisplays()
        }
    }

    private val connectedControllerManager = ConnectedControllerManager()
    private lateinit var emulatorLaunchValidatorDelegate: EmulatorLaunchValidatorDelegate
    private lateinit var emulatorRumbleManager: EmulatorRumbleManager
    private lateinit var frameRenderCoordinator: FrameRenderCoordinator
    private lateinit var choreographerFrameRenderer: ChoreographerFrameRenderer
    private lateinit var mainScreenRenderer: DSRenderer
    private lateinit var melonTouchHandler: MelonTouchHandler
    private lateinit var nativeInputListener: INativeInputListener
    private val frontendInputHandler = object : FrontendInputHandler() {
        var fastForwardEnabled = false
            private set
        var microphoneEnabled = true
            private set

        override fun onSoftInputTogglePressed() {
            binding.viewLayoutControls.toggleSoftInputVisibility()
            presentation?.layoutView?.toggleSoftInputVisibility()
        }

        override fun onPausePressed() {
            viewModel.pauseEmulator(true)
        }

        override fun onFastForwardPressed() {
            fastForwardEnabled = !fastForwardEnabled
            binding.viewLayoutControls.setLayoutComponentToggleState(LayoutComponent.BUTTON_FAST_FORWARD_TOGGLE, fastForwardEnabled)
            presentation?.layoutView?.setLayoutComponentToggleState(LayoutComponent.BUTTON_FAST_FORWARD_TOGGLE, fastForwardEnabled)
            MelonEmulator.setFastForwardEnabled(fastForwardEnabled)
        }

        override fun onMicrophonePressed() {
            microphoneEnabled = !microphoneEnabled
            binding.viewLayoutControls.setLayoutComponentToggleState(LayoutComponent.BUTTON_MICROPHONE_TOGGLE, microphoneEnabled)
            presentation?.layoutView?.setLayoutComponentToggleState(LayoutComponent.BUTTON_MICROPHONE_TOGGLE, microphoneEnabled)
            MelonEmulator.setMicrophoneEnabled(microphoneEnabled)
        }

        override fun onResetPressed() {
            viewModel.resetEmulator()
        }

        override fun onSwapScreens() {
            swapScreen()
        }

        override fun onQuickSave() {
            viewModel.doQuickSave()
        }

        override fun onQuickLoad() {
            viewModel.doQuickLoad()
        }

        override fun onRewind() {
            viewModel.onOpenRewind()
        }
    }
    private val settingsLauncher = registerForActivityResult(ActivityResultContracts.StartActivityForResult()) {
        viewModel.onSettingsChanged()
        setupSustainedPerformanceMode()
        setupFpsCounter()
        viewModel.resumeEmulator()
    }
    private val cheatsLauncher = registerForActivityResult(ActivityResultContracts.StartActivityForResult()) {
        viewModel.onCheatsChanged()
        viewModel.resumeEmulator()
    }
    private val permissionRequestLauncher = registerForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) {
        lifecycleScope.launch {
            it.keys.forEach { permission ->
                permissionHandler.notifyPermissionStatusUpdated(permission)
            }
        }
    }
    private val backPressedCallback = object : OnBackPressedCallback(false) {
        override fun handleOnBackPressed() {
            handleBackPressed()
        }
    }

    private val rewindSaveStateAdapter = RewindSaveStateAdapter {
        viewModel.rewindToState(it)
        closeRewindWindow()
    }
    private val showAchievementList = mutableStateOf(false)
    private val showPendingSubmissionsDialog = mutableStateOf(false)

    private val activeOverlays = EmulatorOverlayTracker(
        onOverlaysCleared = {
            disableScreenTimeOut()
            presentation?.setPauseOverlayVisibility(false)
        },
        onOverlaysPresent = {
            releaseStylus()
            if (::melonTouchHandler.isInitialized) melonTouchHandler.releaseButtons()
            enableScreenTimeOut()
            presentation?.setPauseOverlayVisibility(true)
        }
    )

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        handler = Handler(mainLooper)
        lifecycleOwnerProvider.setCurrentLifecycleOwner(this)
        binding = ActivityEmulatorBinding.inflate(layoutInflater)
        supportRequestWindowFeature(Window.FEATURE_NO_TITLE)
        setContentView(binding.root)
        setupFullscreen()
        ViewCompat.setOnApplyWindowInsetsListener(binding.root) { _, windowInsets ->
            val insets = windowInsets.getInsets(WindowInsetsCompat.Type.displayCutout())
            binding.listRewind.setPadding(insets.left, 0, insets.right, insets.bottom)
            binding.textFps.updateLayoutParams<ConstraintLayout.LayoutParams> {
                setMargins(insets.left, insets.top, insets.right, insets.bottom)
            }

            val uiInsets = Insets(insets.left, insets.top, insets.right, insets.bottom)
            viewModel.setUiInsets(uiInsets)

            WindowInsetsCompat.CONSUMED
        }

        onBackPressedDispatcher.addCallback(backPressedCallback)

        emulatorLaunchValidatorDelegate = EmulatorLaunchValidatorDelegate(this, object : EmulatorLaunchValidatorDelegate.Callback {
            override fun onRomValidated(rom: Rom) {
                viewModel.onRomLaunchValidated(rom)
            }

            override fun onFirmwareValidated(consoleType: ConsoleType) {
                viewModel.onFirmwareLaunchValidated(consoleType)
            }

            override fun onValidationAborted() {
                finish()
            }
        })
        emulatorRumbleManager = EmulatorRumbleManager(this, lifecycleScope, connectedControllerManager)
        frameRenderCoordinator = FrameRenderCoordinator()
        choreographerFrameRenderer = ChoreographerFrameRendererFactory.createFrameRenderer(frameRenderCoordinator)
        melonTouchHandler = MelonTouchHandler()
        melonTouchHandler.pens.redraw = {
            binding.viewLayoutControls.invalidate()
            presentation?.layoutView?.invalidate()
        }
        mainScreenRenderer = DSRenderer(this)
        binding.surfaceMain.apply {
            setRenderer(mainScreenRenderer)
        }

        binding.textFps.visibility = View.INVISIBLE
        restoreSwap = savedInstanceState?.containsKey("twinleaf.swap") == true
        if (savedInstanceState?.getBoolean("twinleaf.swap") == true) binding.viewLayoutControls.swapScreens()
        melonTouchHandler.pens.swapped = binding.viewLayoutControls.areScreensSwapped()
        binding.viewLayoutControls.onScreensLaidOut = ::updateRendererScreenAreas
        binding.viewLayoutControls.touchPicture = { mainScreenRenderer.touchPicture }
        binding.viewLayoutControls.setLayoutComponentViewBuilderFactory(RuntimeLayoutComponentViewBuilderFactory())
        binding.layoutRewind.setOnClickListener {
            closeRewindWindow()
        }
        binding.listRewind.apply {
            val listLayoutManager = LinearLayoutManager(context, LinearLayoutManager.HORIZONTAL, true)
            layoutManager = listLayoutManager
            addItemDecoration(EdgeSpacingDecorator())
            adapter = rewindSaveStateAdapter
        }
        binding.viewLayoutControls.apply {
            setFrontendInputHandler(frontendInputHandler)
            setSystemInputHandler(melonTouchHandler)
        }

        val layoutChangeListener = View.OnLayoutChangeListener { _, left, top, right, bottom, oldLeft, oldTop, oldRight, oldBottom ->
            val oldWith = oldRight - oldLeft
            val oldHeight = oldBottom - oldTop

            val newWidth = right - left
            val newHeight = bottom - top

            if (newWidth != oldWith || newHeight != oldHeight) {
                updateRendererScreenAreas()
                viewModel.setUiSize(newWidth, newHeight)
            }
        }
        binding.viewLayoutControls.addOnLayoutChangeListener(layoutChangeListener)

        updateOrientation(resources.configuration)
        disableScreenTimeOut()

        binding.layoutAchievement.setContent {
            MelonTheme {
                val achievementsViewModel = viewModels<EmulatorRetroAchievementsViewModel>().value

                LaunchedEffect(Unit) {
                    viewModel.achievementsEvent.filterIsInstance<RAEventUi.Reset>().collect {
                        achievementsViewModel.onSessionReset()
                    }
                }

                AchievementUpdatesUi(viewModel)

                if (showAchievementList.value) {
                    AchievementListDialog(
                        viewModel = achievementsViewModel,
                        onDismiss = {
                            activeOverlays.removeActiveOverlay(EmulatorOverlay.ACHIEVEMENTS_DIALOG)
                            viewModel.resumeEmulator()
                            showAchievementList.value = false
                        }
                    )
                }

                if (showPendingSubmissionsDialog.value) {
                    PendingSubmissionsDialog(
                        pendingSubmissionsSummaryFlow = viewModel.pendingSubmissionsSummary,
                        onExit = { viewModel.exitEmulator(force = true) },
                        onCancel = {
                            activeOverlays.removeActiveOverlay(EmulatorOverlay.PENDING_SUBMISSION_CONFIRM_EXIT)
                            viewModel.resumeEmulator()
                            showPendingSubmissionsDialog.value = false
                        }
                    )
                }
            }
        }

        lifecycleScope.launch {
            lifecycle.repeatOnLifecycle(Lifecycle.State.STARTED) {
                permissionHandler.observePermissionRequests().collect {
                    permissionRequestLauncher.launch(arrayOf(it))
                }
            }
        }

        lifecycleScope.launch {
            lifecycle.repeatOnLifecycle(Lifecycle.State.STARTED) {
                viewModel.runtimeLayout.collectLatest {
                    setupSoftInput(it)
                    if (it != null) updateDisplays()
                }
            }
        }
        lifecycleScope.launch {
            lifecycle.repeatOnLifecycle(Lifecycle.State.STARTED) {
                viewModel.controllerConfiguration.collect {
                    setupInputHandling(it)
                    connectedControllerManager.setCurrentControllerConfiguration(it)
                }
            }
        }
        lifecycleScope.launch {
            lifecycle.repeatOnLifecycle(Lifecycle.State.STARTED) {
                connectedControllerManager.controllersState.collect {
                    binding.viewLayoutControls.setConnectedControllersState(it)
                    presentation?.layoutView?.setConnectedControllersState(it)
                }
            }
        }
        lifecycleScope.launch {
            lifecycle.repeatOnLifecycle(Lifecycle.State.STARTED) {
                viewModel.mainScreenBackground.collectLatest {
                    mainScreenRenderer.setBackground(if (panels.enabled) RuntimeBackground.None else it)
                }
            }
        }
        lifecycleScope.launch {
            lifecycle.repeatOnLifecycle(Lifecycle.State.STARTED) {
                viewModel.secondaryScreenBackground.collectLatest {
                    presentation?.updateBackground(if (panels.enabled) RuntimeBackground.None else it)
                }
            }
        }
        lifecycleScope.launch {
            lifecycle.repeatOnLifecycle(Lifecycle.State.STARTED) {
                viewModel.runtimeRendererConfiguration.collectLatest {
                    mainScreenRenderer.updateRendererConfiguration(it)
                    presentation?.updateRendererConfiguration(it)
                }
            }
        }
        lifecycleScope.launch {
            lifecycle.repeatOnLifecycle(Lifecycle.State.STARTED) {
                viewModel.currentFps.collectLatest {
                    if (it == null) {
                        binding.textFps.text = null
                    } else {
                        binding.textFps.text = getString(R.string.info_fps, it)
                    }
                }
            }
        }
        lifecycleScope.launch {
            lifecycle.repeatOnLifecycle(Lifecycle.State.STARTED) {
                viewModel.toastEvent.collectLatest {
                    val (message, duration) = when (it) {
                        ToastEvent.GbaLoadFailed -> R.string.error_load_gba_rom to Toast.LENGTH_SHORT
                        ToastEvent.PackNotInstalled -> R.string.hd_pack_not_installed to Toast.LENGTH_LONG
                        ToastEvent.QuickSaveSuccessful -> R.string.saved to Toast.LENGTH_SHORT
                        ToastEvent.QuickLoadSuccessful -> R.string.loaded to Toast.LENGTH_SHORT
                        ToastEvent.RewindNotEnabled -> R.string.rewind_not_enabled to Toast.LENGTH_SHORT
                        ToastEvent.RewindNotAvailableWhileRAHardcoreModeEnabled -> R.string.rewind_unavailable_ra_hardcore_enabled to Toast.LENGTH_LONG
                        ToastEvent.StateLoadFailed -> R.string.failed_load_state to Toast.LENGTH_SHORT
                        ToastEvent.StateSaveFailed -> R.string.failed_save_state to Toast.LENGTH_SHORT
                        ToastEvent.StateStateDoesNotExist -> R.string.cant_load_empty_slot to Toast.LENGTH_SHORT
                        ToastEvent.CannotUseSaveStatesWhenRAHardcoreIsEnabled -> R.string.save_states_unavailable_ra_hardcore_enabled to Toast.LENGTH_LONG
                        ToastEvent.CannotLoadStateWhenRunningFirmware,
                        ToastEvent.CannotSaveStateWhenRunningFirmware -> R.string.save_states_not_supported to Toast.LENGTH_LONG
                        ToastEvent.CannotSwitchRetroAchievementsMode -> R.string.retro_achievements_relaunch_to_apply_settings to Toast.LENGTH_LONG
                        ToastEvent.GbaModeNotSupported -> R.string.emulator_stop_gba_mode_unsupported to Toast.LENGTH_SHORT
                        ToastEvent.InternalError -> R.string.emulator_stop_internal_error to Toast.LENGTH_LONG
                    }

                    Toast.makeText(this@EmulatorActivity, message, duration).show()
                }
            }
        }
        lifecycleScope.launch {
            lifecycle.repeatOnLifecycle(Lifecycle.State.CREATED) {
                viewModel.uiEvent.collectLatest {
                    when (it) {
                        EmulatorUiEvent.CloseEmulator -> {
                            choreographerFrameRenderer.stopRendering()
                            presentation?.dismiss()
                            finish()
                        }
                        is EmulatorUiEvent.OpenScreen.CheatsScreen -> {
                            val intent = Intent(this@EmulatorActivity, CheatsActivity::class.java)
                            intent.putExtra(CheatsActivity.KEY_ROM_INFO, RomInfoParcelable.fromRomInfo(it.romInfo))
                            cheatsLauncher.launch(intent)
                        }
                        EmulatorUiEvent.OpenScreen.SettingsScreen -> {
                            val settingsIntent = Intent(this@EmulatorActivity, SettingsActivity::class.java)
                            settingsLauncher.launch(settingsIntent)
                        }
                        is EmulatorUiEvent.ShowPauseMenu -> showPauseMenu(it.pauseMenu)
                        is EmulatorUiEvent.ShowRewindWindow -> showRewindWindow(it.rewindWindow)
                        is EmulatorUiEvent.ShowRomSaveStates -> {
                            showSaveStateSlotsDialog(it.saveStates) { slot ->
                                if (it.reason == EmulatorUiEvent.ShowRomSaveStates.Reason.SAVING) {
                                    viewModel.saveStateToSlot(slot)
                                } else {
                                    viewModel.loadStateFromSlot(slot)
                                }
                            }
                        }
                        EmulatorUiEvent.ShowAchievementList -> {
                            activeOverlays.addActiveOverlay(EmulatorOverlay.ACHIEVEMENTS_DIALOG)
                            showAchievementList.value = true
                        }
                        EmulatorUiEvent.ShowPendingSubmissionsDialog -> {
                            activeOverlays.addActiveOverlay(EmulatorOverlay.PENDING_SUBMISSION_CONFIRM_EXIT)
                            showPendingSubmissionsDialog.value = true
                        }
                    }
                }
            }
        }
        lifecycleScope.launch {
            lifecycle.repeatOnLifecycle(Lifecycle.State.STARTED) {
                viewModel.rumbleEvent.collect {
                    when (it) {
                        is RumbleEvent.RumbleStart -> emulatorRumbleManager.startRumbling()
                        RumbleEvent.RumbleStop -> emulatorRumbleManager.stopRumbling()
                    }
                }
            }
        }
        lifecycleScope.launch {
            lifecycle.repeatOnLifecycle(Lifecycle.State.CREATED) {
                viewModel.emulatorState.collectLatest {
                    if (!it.isRunning()) {
                        game = null
                        melonTouchHandler.pens.profile = null
                    }
                    when (it) {
                        is EmulatorState.Uninitialized -> {
                            binding.viewLayoutControls.isInvisible = true
                            binding.textFps.isGone = true
                            binding.textLoading.isGone = true
                        }
                        is EmulatorState.ValidatingFirmware -> {
                            showLoadingState()
                            emulatorLaunchValidatorDelegate.validateFirmware(it.consoleType)
                        }
                        is EmulatorState.ValidatingRom -> {
                            showLoadingState()
                            emulatorLaunchValidatorDelegate.validateRom(it.rom)
                        }
                        EmulatorState.LoadingFirmware,
                        EmulatorState.LoadingRom -> showLoadingState()
                        is EmulatorState.RunningRom,
                        is EmulatorState.RunningFirmware -> {
                            setupSustainedPerformanceMode()
                            setupFpsCounter()
                            binding.textLoading.isGone = true
                            binding.viewLayoutControls.isVisible = true
                            backPressedCallback.isEnabled = true
                            game = if (it is EmulatorState.RunningRom) {
                                try {
                                    profiles.identify(this@EmulatorActivity, it.rom)
                                } catch (cancel: CancellationException) {
                                    throw cancel
                                } catch (_: Exception) {
                                    Toast.makeText(this@EmulatorActivity, "Game profile unavailable", Toast.LENGTH_SHORT).show()
                                    null
                                }
                            } else null
                            applyProfile()
                        }
                        is EmulatorState.RomLoadError -> {
                            binding.viewLayoutControls.isInvisible = true
                            binding.textFps.isGone = true
                            binding.textLoading.isGone = true
                            showRomLoadErrorDialog()
                        }
                        is EmulatorState.FirmwareLoadError -> {
                            binding.viewLayoutControls.isInvisible = true
                            binding.textFps.isGone = true
                            binding.textLoading.isGone = true
                            showFirmwareLoadErrorDialog(it)
                        }
                        is EmulatorState.RomNotFoundError -> {
                            binding.viewLayoutControls.isInvisible = true
                            binding.textFps.isGone = true
                            binding.textLoading.isGone = true
                            showRomNotFoundDialog(it.romPath)
                        }
                    }
                }
            }
        }
        lifecycleScope.launch {
            lifecycle.repeatOnLifecycle(Lifecycle.State.STARTED) {
                WindowInfoTracker.getOrCreate(this@EmulatorActivity).windowLayoutInfo(this@EmulatorActivity).collect {
                    val folds = it.displayFeatures.mapNotNull {
                        if (it is FoldingFeature) {
                            ScreenFold(
                                orientation = if (it.orientation == FoldingFeature.Orientation.HORIZONTAL) Orientation.LANDSCAPE else Orientation.PORTRAIT,
                                type = if (it.isSeparating) ScreenFold.FoldType.SEAMLESS else ScreenFold.FoldType.GAP,
                                foldBounds = Rect(it.bounds.left, it.bounds.top, it.bounds.width(), it.bounds.height())
                            )
                        } else {
                            null
                        }
                    }
                    viewModel.setScreenFolds(folds)
                }
            }
        }
        lifecycleScope.launch {
            lifecycle.repeatOnLifecycle(Lifecycle.State.CREATED) {
                appForegroundStateObserver.onAppMovedToBackgroundEvent.collect {
                    detachPeer()
                }
            }
        }
    }

    override fun onStart() {
        super.onStart()
        started = true
        updateDisplays(force = true)
        getSystemService<DisplayManager>()?.registerDisplayListener(displayListener, null)
        getSystemService<InputManager>()?.registerInputDeviceListener(connectedControllerManager, null)
        connectedControllerManager.startTrackingControllers()
        frameRenderCoordinator.addSurface(binding.surfaceMain)
    }

    @Inject lateinit var profiles: ProfileStore
    @Inject lateinit var packs: PackStore
    private var game: GameIdentity? = null
    private val gameKey get() = game?.key
    private var restoreSwap = false
    private val profileEditor = registerForActivityResult(ActivityResultContracts.StartActivityForResult()) {
        if (it.resultCode == RESULT_OK) applyProfile()
    }

    private fun applyProfile() {
        releaseStylus()
        val profile = gameKey?.let { runCatching { profiles.read(this, it) }.getOrNull() }
        if (!restoreSwap && binding.viewLayoutControls.areScreensSwapped() != (profile?.get(Field.layout) == 1)) {
            swapScreen()
        }
        // Swapping cancels an existing stroke. Arm the new steering profile afterwards.
        melonTouchHandler.pens.profile = profile
        viewModel.setGraphics(GraphicsChoice.from(profile, supportsScaled3D(), game?.widescreen))
        restoreSwap = false
    }

    private fun openProfile() {
        val game = game
        val rom = (viewModel.emulatorState.value as? EmulatorState.RunningRom)?.rom
        if (game == null || rom == null) {
            Toast.makeText(this, "No verified game identity yet", Toast.LENGTH_SHORT).show()
            viewModel.resumeEmulator()
            return
        }
        profileEditor.launch(ProfileActivity.intent(this, game, rom.config.customName ?: rom.name))
    }

    private val panels by lazy { ThorSettings(this) }
    private var identification: ThorIdentification? = null
    private var started = false
    private var hostUpper: Boolean? = null

    private fun releaseStylus() {
        if (::melonTouchHandler.isInitialized) melonTouchHandler.pens.cancel()
        binding.viewLayoutControls.releaseStylus()
        presentation?.layoutView?.releaseStylus()
    }

    private fun detachPeer() {
        releaseStylus()
        val previous = presentation
        presentation = null
        previous?.dismiss()
    }

    private fun updateDisplays(force: Boolean = false) {
        if (!started || isFinishing || isDestroyed || identification != null) return
        val host = ContextCompat.getDisplayOrDefault(this)
        val candidates = secondaryDisplaySelector.candidates(this)
        if (candidates.isNotEmpty() && !panels.enabled) panels.enable()
        val route = panels.route(host.panel(), candidates.map { it.panel() })
        val peer = candidates.firstOrNull { it.displayId == route.peer?.id }
        val previous = presentation
        val previousRole = hostUpper
        if (peer == null || previous == null || previous.display.displayId != peer.displayId || !previous.isShowing) {
            if (previous != null) detachPeer()
            if (peer != null && peer.isValid) {
                try {
                    showExternalDisplay(peer)
                } catch (error: RuntimeException) {
                    if (error !is WindowManager.InvalidDisplayException && error !is WindowManager.BadTokenException &&
                        error !is SecurityException && error !is IllegalArgumentException) throw error
                    android.util.Log.w("Twinleaf", "Presentation unavailable, using stacked LCDs", error)
                    detachPeer()
                }
            }
        }
        hostUpper = if (presentation == null) null else route.hostUpper
        if (panels.enabled && (force || !panelsConfigured || previous !== presentation || previousRole != hostUpper)) {
            panelsConfigured = true
            releaseStylus()
            binding.viewLayoutControls.configurePanels(panels, hostUpper)
            presentation?.layoutView?.configurePanels(panels, !route.hostUpper)
            mainScreenRenderer.setBackground(RuntimeBackground.None)
            presentation?.updateBackground(RuntimeBackground.None)
        }
        // Thor viewports use the actual laid-out windows, independent of the upstream layout editor.
        viewModel.setConnectedDisplays(deviceLayoutDisplayMapper.mapDisplaysToLayoutDisplays(host, null))
        if (force || previous !== presentation || previousRole != hostUpper) mountQuickMenu()
        if (route.identify && !activeOverlays.hasActiveOverlays() && viewModel.emulatorState.value.isRunning()) {
            identifyPanels()
        }
    }

    private var panelsConfigured = false

    private fun identifyPanels() {
        if (identification != null || !started) return
        detachPeer()
        hostUpper = null
        binding.viewLayoutControls.configurePanels(panels, null)
        activeOverlays.addActiveOverlay(EmulatorOverlay.PANEL_SETTINGS)
        viewModel.pauseEmulator(false)
        identification = ThorIdentification(this, panels) {
            identification = null
            finishPanelSettings()
        }.also {
            it.show(ContextCompat.getDisplayOrDefault(this).panel(), secondaryDisplaySelector.candidates(this))
        }
    }

    private fun finishPanelSettings() {
        activeOverlays.removeActiveOverlay(EmulatorOverlay.PANEL_SETTINGS)
        updateDisplays(force = true)
        if (lifecycle.currentState.isAtLeast(Lifecycle.State.RESUMED) && !activeOverlays.hasActiveOverlays()) {
            viewModel.resumeEmulator()
        }
    }

    private fun startCalibration() {
        if (presentation == null) {
            Toast.makeText(this, "Connect both panels to calibrate", Toast.LENGTH_SHORT).show()
            return
        }
        if (binding.viewLayoutControls.areScreensSwapped()) swapScreen()
        activeOverlays.addActiveOverlay(EmulatorOverlay.PANEL_SETTINGS)
        val original = panels.widthTrim
        var keep = false
        val ui = me.magnum.melonds.profiles.TwinUi(this)
        val label = ui.label("", 15, ui.ink, true)
        fun adjust(value: Int) {
            panels.widthTrim = value
            val trim = panels.widthTrim
            label.text = "Upper ${100 - maxOf(trim, 0)}%   /   Lower ${100 + minOf(trim, 0)}%"
            binding.viewLayoutControls.calibrating = true
            presentation?.layoutView?.calibrating = true
            updateDisplays(force = true)
        }
        val content = with(ui) {
            column(12).apply {
                setBackgroundColor(paper)
                place(label)
                place(label("Align the rulers across the hinge. The trimmed LCD uses fractional scaling.", 13, soft))
                place(row().apply {
                    place(button("Lower −") { adjust(panels.widthTrim - 1) }, 1f)
                    place(button("Reset") { adjust(0) }, 1f)
                    place(button("Upper −") { adjust(panels.widthTrim + 1) }, 1f)
                })
            }
        }
        adjust(original)
        presentation?.setPauseOverlayVisibility(true, dim = false)
        AlertDialog.Builder(this).setView(content)
            .setPositiveButton("Save") { _, _ -> keep = true }
            .setNegativeButton("Cancel", null)
            .setOnDismissListener {
                if (!keep) panels.widthTrim = original
                binding.viewLayoutControls.calibrating = false
                presentation?.layoutView?.calibrating = false
                finishPanelSettings()
            }.show().window?.let { dialog ->
                dialog.setDimAmount(0f)
                dialog.setGravity(if (hostUpper == false) android.view.Gravity.BOTTOM else android.view.Gravity.TOP)
            }
    }

    private fun showPanelSettings() {
        activeOverlays.addActiveOverlay(EmulatorOverlay.PANEL_SETTINGS)
        val options = arrayOf(
            "Auto · reset assignment", "Assign displays", "Swap screens", "Single screen",
            "Integer scaling · " + if (panels.integer) "On" else "Off",
            "Average fingers · " + if (panels.average) "On" else "Off",
            "Classic · reset screen order", "Touch Focus", "Match physical widths",
        )
        AlertDialog.Builder(this).setTitle("Thor Dual")
            .setItems(options) { _, index ->
                panels.enable()
                when (index) {
                    0 -> panels.reset()
                    1 -> identifyPanels()
                    2 -> swapScreen()
                    3 -> panels.singleScreen()
                    4 -> panels.toggleInteger()
                    5 -> panels.toggleAverage()
                    6 -> if (binding.viewLayoutControls.areScreensSwapped()) swapScreen()
                    7 -> if (!binding.viewLayoutControls.areScreensSwapped()) swapScreen()
                    8 -> startCalibration()
                }
            }
            .setOnDismissListener { finishPanelSettings() }
            .show()
    }

    private fun showExternalDisplay(secondaryDisplay: Display) {
        presentation = ExternalPresentation(
            context = this,
            display = secondaryDisplay,
            frameRenderCoordinator = frameRenderCoordinator,
        ).apply {
            layoutView.apply {
                setLayoutComponentViewBuilderFactory(RuntimeLayoutComponentViewBuilderFactory())
                setFrontendInputHandler(frontendInputHandler)
                setSystemInputHandler(melonTouchHandler)
                viewModel.runtimeLayout.value?.let {
                    updateLayout(it)
                }

                setLayoutComponentToggleState(LayoutComponent.BUTTON_FAST_FORWARD_TOGGLE, frontendInputHandler.fastForwardEnabled)
                setLayoutComponentToggleState(LayoutComponent.BUTTON_MICROPHONE_TOGGLE, frontendInputHandler.microphoneEnabled)
                setConnectedControllersState(connectedControllerManager.controllersState.value)
            }

            updateRendererConfiguration(viewModel.runtimeRendererConfiguration.value)
            updateBackground(viewModel.secondaryScreenBackground.value)
            if (binding.viewLayoutControls.areScreensSwapped()) {
                swapScreens()
            }
            if (activeOverlays.hasActiveOverlays()) {
                setPauseOverlayVisibility(true)
            }

            setOnDismissListener {
                if (presentation === this) {
                    presentation = null
                    releaseStylus()
                    hostUpper = null
                    mountQuickMenu()
                    binding.viewLayoutControls.configurePanels(panels, null)
                    handler.postDelayed({ updateDisplays(force = true) }, 300L)
                }
            }
            show()
        }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)

        val launchArgs = LaunchArgs.fromIntent(intent)
        // Invalid arguments. Ignore completely
        if (launchArgs == null)
            return

        if (viewModel.emulatorState.value.isRunning()) {
            viewModel.pauseEmulator(false)

            activeOverlays.addActiveOverlay(EmulatorOverlay.SWITCH_NEW_ROM_DIALOG)
            AlertDialog.Builder(this)
                    .setTitle(getString(R.string.title_emulator_running))
                    .setMessage(getString(R.string.message_stop_emulation))
                    .setPositiveButton(R.string.ok) { _, _ ->
                        setIntent(intent)
                        viewModel.relaunchWithNewArgs(launchArgs)
                    }
                    .setNegativeButton(R.string.no) { dialog, _ ->
                        dialog.cancel()
                    }
                    .setOnDismissListener {
                        activeOverlays.removeActiveOverlay(EmulatorOverlay.SWITCH_NEW_ROM_DIALOG)
                    }
                    .setOnCancelListener {
                        viewModel.resumeEmulator()
                    }
                    .show()
        }
    }

    override fun onResume() {
        super.onResume()
        frameRenderCoordinator.frameSamples.reset()
        updateDisplays()
        choreographerFrameRenderer.startRendering()

        if (!activeOverlays.hasActiveOverlays()) {
            disableScreenTimeOut()
            viewModel.resumeEmulator()
        }
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (!hasFocus && ::binding.isInitialized) releaseStylus()
        setupFullscreen()
    }

    private fun setupFullscreen() {
        window.insetsControllerCompat?.let {
            it.hide(WindowInsetsCompat.Type.navigationBars())
            it.systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        }
    }

    private fun setupSustainedPerformanceMode() {
        window.setSustainedPerformanceMode(viewModel.isSustainedPerformanceModeEnabled())
    }

    private fun setupFpsCounter() {
        val fpsCounterPosition = viewModel.getFpsCounterPosition()
        if (fpsCounterPosition == FpsCounterPosition.HIDDEN) {
            binding.textFps.isGone = true
        } else {
            binding.textFps.isVisible = true
            val newParams = binding.textFps.layoutParams as ConstraintLayout.LayoutParams
            when (fpsCounterPosition) {
                FpsCounterPosition.TOP_LEFT -> {
                    newParams.topToTop = ConstraintLayout.LayoutParams.PARENT_ID
                    newParams.leftToLeft = ConstraintLayout.LayoutParams.PARENT_ID
                }
                FpsCounterPosition.TOP_CENTER -> {
                    newParams.topToTop = ConstraintLayout.LayoutParams.PARENT_ID
                    newParams.leftToLeft = ConstraintLayout.LayoutParams.PARENT_ID
                    newParams.rightToRight = ConstraintLayout.LayoutParams.PARENT_ID
                }
                FpsCounterPosition.TOP_RIGHT -> {
                    newParams.topToTop = ConstraintLayout.LayoutParams.PARENT_ID
                    newParams.rightToRight = ConstraintLayout.LayoutParams.PARENT_ID
                }
                FpsCounterPosition.BOTTOM_LEFT -> {
                    newParams.bottomToBottom = ConstraintLayout.LayoutParams.PARENT_ID
                    newParams.leftToLeft = ConstraintLayout.LayoutParams.PARENT_ID
                }
                FpsCounterPosition.BOTTOM_CENTER -> {
                    newParams.bottomToBottom = ConstraintLayout.LayoutParams.PARENT_ID
                    newParams.leftToLeft = ConstraintLayout.LayoutParams.PARENT_ID
                    newParams.rightToRight = ConstraintLayout.LayoutParams.PARENT_ID
                }
                FpsCounterPosition.BOTTOM_RIGHT -> {
                    newParams.bottomToBottom = ConstraintLayout.LayoutParams.PARENT_ID
                    newParams.rightToRight = ConstraintLayout.LayoutParams.PARENT_ID
                }
                FpsCounterPosition.HIDDEN -> { /* Do nothing here */ }
            }
            binding.textFps.layoutParams = newParams
        }
    }

    private fun setupSoftInput(layoutConfiguration: RuntimeInputLayoutConfiguration?) {
        releaseStylus()
        if (layoutConfiguration != null) {
            setLayoutOrientation(layoutConfiguration.layoutOrientation)
            with(binding.viewLayoutControls) {
                instantiateLayout(layoutConfiguration, LayoutTarget.MAIN_SCREEN)
                setLayoutComponentToggleState(LayoutComponent.BUTTON_FAST_FORWARD_TOGGLE, frontendInputHandler.fastForwardEnabled)
                setLayoutComponentToggleState(LayoutComponent.BUTTON_MICROPHONE_TOGGLE, frontendInputHandler.microphoneEnabled)
            }
            handler.post {
                updateRendererScreenAreas()
            }

            presentation?.apply {
                updateLayout(layoutConfiguration)
                layoutView.setLayoutComponentToggleState(LayoutComponent.BUTTON_FAST_FORWARD_TOGGLE, frontendInputHandler.fastForwardEnabled)
                layoutView.setLayoutComponentToggleState(LayoutComponent.BUTTON_MICROPHONE_TOGGLE, frontendInputHandler.microphoneEnabled)
            }
        } else {
            binding.viewLayoutControls.destroyLayout()
            presentation?.layoutView?.destroyLayout()
        }
    }

    private fun swapScreen() {
        releaseStylus()
        binding.viewLayoutControls.swapScreens()
        melonTouchHandler.pens.swapped = binding.viewLayoutControls.areScreensSwapped()
        presentation?.swapScreens()

        updateRendererScreenAreas()
    }

    private fun updateRendererScreenAreas() {
        val (topScreen, bottomScreen) = if (binding.viewLayoutControls.areScreensSwapped()) {
            LayoutComponent.BOTTOM_SCREEN to LayoutComponent.TOP_SCREEN
        } else {
            LayoutComponent.TOP_SCREEN to LayoutComponent.BOTTOM_SCREEN
        }
        val topView = binding.viewLayoutControls.getLayoutComponentView(topScreen)
        val bottomView = binding.viewLayoutControls.getLayoutComponentView(bottomScreen)
        mainScreenRenderer.updateScreenAreas(
            topView?.getRect(),
            bottomView?.getRect(),
            topView?.baseAlpha ?: 1f,
            bottomView?.baseAlpha ?: 1f,
            topView?.onTop ?: false,
            bottomView?.onTop ?: false,
            binding.viewLayoutControls.wideViewport(9),
            binding.viewLayoutControls.wideViewport(10),
        )
    }

    private fun setupInputHandling(controllerConfiguration: ControllerConfiguration) {
        nativeInputListener = InputProcessor(controllerConfiguration, melonTouchHandler, frontendInputHandler)
    }

    private fun handleBackPressed() {
        if (quickMenu != null) {
            quickMenu?.resume()
        } else if (isRewindWindowOpen()) {
            closeRewindWindow()
        } else {
            viewModel.pauseEmulator(true)
        }
    }

    private var quickMenu: QuickMenu? = null
    private val menuKeys = mutableSetOf<Int>()

    private fun mountQuickMenu() {
        val menu = quickMenu ?: return
        presentation?.setPauseOverlayVisibility(true, dim = false)
        menu.mount(presentation?.takeIf { hostUpper == true })
    }

    private fun graphicsActions(key: GameKey): List<QuickMenu.Action> {
        val canScale = supportsScaled3D()
        val saved = profiles.read(this, key) ?: GameProfile.empty(key)
        var draft = saved
        val widescreen = game?.widescreen
        fun choice(field: Field, values: List<Int> = field.range.toList(), effective: (Int) -> Int = { it }): QuickMenu.Action {
            fun value() = effective(draft[field])
            fun caption() = field.title + "\n" + field.describe(value())
            return QuickMenu.Action(caption(), cycle = {
                val next = values[(values.indexOf(value()) + 1) % values.size]
                draft = draft.copy(overrides = draft.overrides + (field.name to next))
                caption()
            })
        }
        val installed = if (canScale) packs.installed(key).map { it.manifest } else emptyList()
        fun packName() = "HD pack\n" + (installed.find { it.id == draft.assetPackId }?.name
            ?: if (draft.assetPackId == null) "Off" else "Not installed")
        val packChoice = when {
            !canScale -> QuickMenu.Action("HD pack\nNeeds ES 3.1", enabled = false)
            installed.isEmpty() -> QuickMenu.Action("HD pack\nImport") { openProfile() }
            else -> QuickMenu.Action(packName(), cycle = {
                val next = installed.indexOfFirst { it.id == draft.assetPackId } + 1
                draft = draft.copy(assetPackId = installed.getOrNull(next)?.id)
                packName()
            })
        }
        fun cameraName() = if (HorizonCamera.enabled(draft)) "Camera\n16:9" else "Camera\n4:3"
        val compare = if (viewModel.showingOriginal) "Use profile" else "Original"
        return listOf(
            QuickMenu.Action(compare) {
                viewModel.setGraphics(GraphicsChoice.from(saved, canScale, widescreen).copy(original = !viewModel.showingOriginal))
                viewModel.resumeEmulator()
            },
            QuickMenu.Action("Save & play") {
                if (draft != saved) profiles.save(this, key, draft)
                viewModel.setGraphics(GraphicsChoice.from(draft, canScale, widescreen))
                viewModel.resumeEmulator()
            },
            QuickMenu.Action("Global video") {
                settingsLauncher.launch(Intent(this, SettingsActivity::class.java)
                    .putExtra(SettingsActivity.KEY_ENTRY_POINT, SettingsActivity.VIDEO))
            },
            choice(Field.topFilter),
            choice(Field.touchFilter),
            if (canScale) choice(Field.scale3d)
            else QuickMenu.Action("3D · 1× only\nNeeds ES 3.1", enabled = false),
            packChoice,
            when {
                key == HorizonCamera.game -> QuickMenu.Action(cameraName(), cycle = {
                    draft = draft.copy(cameraRule = if (HorizonCamera.enabled(draft)) null else HorizonCamera.ID)
                    cameraName()
                })
                widescreen == null && !canScale -> QuickMenu.Action("Widescreen\nNo patch", enabled = false)
                else -> {
                    val best = widescreen?.best ?: 0
                    choice(Field.widescreen, Widescreen.choices(best, canScale)) { Widescreen.effective(it, best, canScale) }
                }
            },
        )
    }

    private fun graphicsSummary(): String {
        val current = viewModel.runtimeRendererConfiguration.value ?: return "Waiting for renderer"
        val engine = if (current.usesGl) "OpenGL" else "Software"
        val fps = viewModel.currentFps.value?.let { "$it emulated fps" } ?: "Warming up"
        val sample = frameRenderCoordinator.frameSamples.snapshot()
        val time = if (sample == null || sample.count < 30) "Collecting frames" else
            "Submit p95 %.1f ms · %d frames".format(sample.p95Millis, sample.count)
        val pack = viewModel.packCounts?.takeIf { !viewModel.showingOriginal }?.let {
            "\n${viewModel.packName}   ·   ${it.textures} of ${it.seen} textures" +
                if (it.letters > 0) "   ·   ${it.letters} letters" else ""
        }.orEmpty()
        val sidesVisible = mainScreenRenderer.sidesVisible || presentation?.sidesVisible == true
        val widescreen = viewModel.widescreenStatus(sidesVisible, presentation != null)?.let { "\n$it" }.orEmpty()
        return "$engine ${current.resolutionScaling}×   ·   $fps   ·   $time$pack$widescreen"
    }

    private fun showPauseMenu(pauseMenu: PauseMenu) {
        if (quickMenu != null) return
        activeOverlays.addActiveOverlay(EmulatorOverlay.PAUSE_MENU)
        val rom = (viewModel.emulatorState.value as? EmulatorState.RunningRom)?.rom
        val title = rom?.config?.customName ?: rom?.name ?: getString(R.string.pause)
        val session = mutableListOf(QuickMenu.Action("Resume") { viewModel.resumeEmulator() })
        val tools = mutableListOf(QuickMenu.Action("Display") { showPanelSettings() })
        if (rom != null) tools.add(QuickMenu.Action("Profile") { openProfile() })
        for ((name, section) in listOf("Global video" to SettingsActivity.VIDEO,
            "Sound" to SettingsActivity.AUDIO, "Controls" to SettingsActivity.INPUT)) {
            tools.add(QuickMenu.Action(name) {
                settingsLauncher.launch(Intent(this, SettingsActivity::class.java)
                    .putExtra(SettingsActivity.KEY_ENTRY_POINT, section))
            })
        }
        for (option in pauseMenu.options) {
            val section = if (option.textResource == R.string.settings) tools else session
            section.add(QuickMenu.Action(getString(option.textResource)) {
                viewModel.onPauseMenuOptionSelected(option)
            })
        }
        val sections = mutableListOf<Pair<String, List<QuickMenu.Action>>>("Game" to session, "Tools" to tools)
        if (rom != null) gameKey?.let { key ->
            runCatching { graphicsActions(key) }.onSuccess { actions -> sections.add("Graphics" to actions) }
        }
        val heading = if (viewModel.showingOriginal) "$title   ·   Original" else title
        quickMenu = QuickMenu(this, heading, graphicsSummary(), sections) { action ->
            frameRenderCoordinator.frameSamples.reset()
            quickMenu?.close()
            quickMenu = null
            activeOverlays.removeActiveOverlay(EmulatorOverlay.PAUSE_MENU)
            action()
        }
        mountQuickMenu()
    }

    private fun disableScreenTimeOut() {
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
    }

    private fun enableScreenTimeOut() {
        window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        val code = event.keyCode
        if (event.action == KeyEvent.ACTION_UP && menuKeys.remove(code)) return true
        if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) menuKeys.remove(code)
        if (code in menuKeys) return true
        quickMenu?.let { menu ->
            if (code == KeyEvent.KEYCODE_VOLUME_UP || code == KeyEvent.KEYCODE_VOLUME_DOWN ||
                code == KeyEvent.KEYCODE_VOLUME_MUTE) return super.dispatchKeyEvent(event)
            if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) {
                menuKeys.add(code)
                menu.onKey(code)
            }
            return true
        }
        if (!activeOverlays.hasActiveOverlays() && ::nativeInputListener.isInitialized && nativeInputListener.onKeyEvent(event))
            return true

        return super.dispatchKeyEvent(event)
    }

    override fun dispatchGenericMotionEvent(event: MotionEvent): Boolean {
        if (quickMenu != null && event.isFromSource(android.view.InputDevice.SOURCE_CLASS_JOYSTICK)) return true
        if (!activeOverlays.hasActiveOverlays() && ::nativeInputListener.isInitialized && nativeInputListener.onMotionEvent(event))
            return true

        return super.dispatchGenericMotionEvent(event)
    }

    private fun isRewindWindowOpen(): Boolean {
        return binding.root.currentState == R.id.rewind_visible
    }

    private fun showSaveStateSlotsDialog(slots: List<SaveStateSlot>, onSlotPicked: (SaveStateSlot) -> Unit) {
        val dateFormatter = SimpleDateFormat("EEE, dd MMM yyyy", ConfigurationCompat.getLocales(resources.configuration)[0])
        val timeFormatter = SimpleDateFormat("kk:mm:ss", ConfigurationCompat.getLocales(resources.configuration)[0])
        var dialog: AlertDialog? = null
        var adapter: SaveStateAdapter? = null

        adapter = SaveStateAdapter(
            slots = slots,
            picasso = picasso,
            dateFormat = dateFormatter,
            timeFormat = timeFormatter,
            onSlotSelected = {
                dialog?.dismiss()
                onSlotPicked(it)
            },
            onDeletedSlot = {
                viewModel.deleteSaveStateSlot(it)?.let { newSlots ->
                    adapter?.updateSaveStateSlots(newSlots)
                }
            },
        )

        val recyclerView = RecyclerView(this).apply {
            val layoutManager = LinearLayoutManager(this@EmulatorActivity)
            this.layoutManager = layoutManager
            addItemDecoration(DividerItemDecoration(context, layoutManager.orientation))
            this.adapter = adapter
            descendantFocusability = ViewGroup.FOCUS_AFTER_DESCENDANTS
        }

        activeOverlays.addActiveOverlay(EmulatorOverlay.SAVE_STATES_DIALOG)

        dialog = AlertDialog.Builder(this)
            .setTitle(getString(R.string.save_slot))
            .setView(recyclerView)
            .setNegativeButton(R.string.cancel) { _dialog, _ ->
                _dialog.cancel()
            }
            .setOnDismissListener {
                activeOverlays.removeActiveOverlay(EmulatorOverlay.SAVE_STATES_DIALOG)
            }
            .setOnCancelListener {
                viewModel.resumeEmulator()
            }
            .show()
    }

    private fun showRomLoadErrorDialog() {
        activeOverlays.addActiveOverlay(EmulatorOverlay.ROM_LOAD_ERROR_DIALOG)
        AlertDialog.Builder(this)
            .setCancelable(false)
            .setTitle(R.string.error_load_rom)
            .setMessage(R.string.error_load_rom_message)
            .setPositiveButton(R.string.ok) { dialog, _ ->
                dialog.dismiss()
                finish()
            }
            .show()
    }

    private fun showRomNotFoundDialog(romPath: String) {
        activeOverlays.addActiveOverlay(EmulatorOverlay.ROM_NOT_FOUND_DIALOG)
        AlertDialog.Builder(this)
            .setTitle(R.string.error_rom_not_found)
            .setMessage(getString(R.string.error_rom_not_found_info, romPath))
            .setPositiveButton(R.string.ok) { _, _ ->
                finish()
            }
            .setOnDismissListener {
                finish()
            }
            .show()
    }

    private fun showFirmwareLoadErrorDialog(error: EmulatorState.FirmwareLoadError) {
        activeOverlays.addActiveOverlay(EmulatorOverlay.FIRMWARE_LOAD_ERROR_DIALOG)
        AlertDialog.Builder(this)
            .setCancelable(false)
            .setTitle(R.string.error_load_firmware)
            .setMessage(resources.getString(R.string.error_load_firmware_message, error.reason.toString()))
            .setPositiveButton(R.string.ok) { dialog, _ ->
                dialog.dismiss()
                finish()
            }
            .show()
    }

    private fun showRewindWindow(rewindWindow: RewindWindow) {
        activeOverlays.addActiveOverlay(EmulatorOverlay.REWIND_WINDOW)
        binding.root.transitionToState(R.id.rewind_visible)
        rewindSaveStateAdapter.setRewindWindow(rewindWindow)
    }

    private fun closeRewindWindow() {
        activeOverlays.removeActiveOverlay(EmulatorOverlay.REWIND_WINDOW)
        binding.root.transitionToState(R.id.rewind_hidden)
        viewModel.resumeEmulator()
    }

    private fun showLoadingState() {
        binding.viewLayoutControls.isInvisible = true
        binding.textFps.isGone = true
        binding.textLoading.isVisible = true
    }

    private fun updateOrientation(configuration: Configuration) {
        val orientation = if (configuration.orientation == Configuration.ORIENTATION_PORTRAIT) {
            Orientation.PORTRAIT
        } else {
            Orientation.LANDSCAPE
        }
        viewModel.setSystemOrientation(orientation)
    }

    override fun onSaveInstanceState(outState: Bundle) {
        outState.putBoolean("twinleaf.swap", binding.viewLayoutControls.areScreensSwapped())
        super.onSaveInstanceState(outState)
    }

    override fun onPause() {
        releaseStylus()
        super.onPause()
        enableScreenTimeOut()
        choreographerFrameRenderer.stopRendering()
        viewModel.pauseEmulator(false)
    }

    override fun onConfigurationChanged(newConfig: Configuration) {
        super.onConfigurationChanged(newConfig)
        updateOrientation(newConfig)
        // There is an issue in which, after moving the app to a different display, the app reports that it is still running on the previous display. Adding a frame of delay
        // seems to fix the problem.
        handler.post {
            updateDisplays()
        }
    }

    override fun onStop() {
        started = false
        identification?.dismiss()
        detachPeer()
        super.onStop()
        getSystemService<DisplayManager>()?.unregisterDisplayListener(displayListener)
        getSystemService<InputManager>()?.unregisterInputDeviceListener(connectedControllerManager)
        connectedControllerManager.stopTrackingControllers()
        frameRenderCoordinator.removeSurface(binding.surfaceMain)
    }

    override fun onDestroy() {
        quickMenu?.close()
        quickMenu = null
        detachPeer()
        super.onDestroy()
        frameRenderCoordinator.stop()
    }
}