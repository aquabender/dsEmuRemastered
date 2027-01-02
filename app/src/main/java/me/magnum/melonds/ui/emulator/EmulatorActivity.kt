package me.magnum.melonds.ui.emulator

import android.content.Context
import android.content.Intent
import android.content.res.Configuration
import android.hardware.display.DisplayManager
import android.hardware.input.InputManager
import android.os.Build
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
import androidx.recyclerview.widget.LinearLayoutManager
import androidx.window.layout.FoldingFeature
import androidx.window.layout.WindowInfoTracker
import dagger.hilt.android.AndroidEntryPoint
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.flow.filterIsInstance
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import me.magnum.melonds.MelonEmulator
import me.magnum.melonds.R
import me.magnum.melonds.common.PermissionHandler
import me.magnum.melonds.databinding.ActivityEmulatorBinding
import me.magnum.melonds.domain.model.ConsoleType
import me.magnum.melonds.domain.model.ControllerConfiguration
import me.magnum.melonds.domain.model.FpsCounterPosition
import me.magnum.melonds.domain.model.Input
import me.magnum.melonds.domain.model.Rect
import me.magnum.melonds.domain.model.RuntimeBackground
import me.magnum.melonds.domain.model.layout.Insets
import me.magnum.melonds.domain.model.layout.LayoutComponent
import me.magnum.melonds.domain.model.layout.ScreenFold
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.domain.model.ui.Orientation
import me.magnum.melonds.extensions.insetsControllerCompat
import me.magnum.melonds.extensions.setLayoutOrientation
import me.magnum.melonds.impl.emulator.LifecycleOwnerProvider
import me.magnum.melonds.impl.layout.DeviceLayoutDisplayMapper
import me.magnum.melonds.impl.layout.OnePanel
import me.magnum.melonds.impl.layout.SecondaryDisplaySelector
import me.magnum.melonds.impl.layout.ThorSettings
import me.magnum.melonds.impl.layout.panel
import me.magnum.melonds.impl.system.AppForegroundStateObserver
import me.magnum.melonds.impl.system.CrashReport
import me.magnum.melonds.parcelables.RomParcelable
import me.magnum.melonds.profiles.Field
import me.magnum.melonds.profiles.GameIdentity
import me.magnum.melonds.profiles.GraphicsChoice
import me.magnum.melonds.profiles.supportsScaled3D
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
import me.magnum.melonds.ui.emulator.model.RAEventUi
import me.magnum.melonds.ui.emulator.model.RumbleEvent
import me.magnum.melonds.ui.emulator.model.RuntimeInputLayoutConfiguration
import me.magnum.melonds.ui.emulator.model.ToastEvent
import me.magnum.melonds.ui.emulator.render.ChoreographerFrameRenderer
import me.magnum.melonds.ui.emulator.render.ChoreographerFrameRendererFactory
import me.magnum.melonds.ui.emulator.render.ExternalPresentation
import me.magnum.melonds.ui.emulator.render.FrameRenderCoordinator
import me.magnum.melonds.ui.emulator.render.PlayCost
import me.magnum.melonds.ui.emulator.render.SceneCamera
import me.magnum.melonds.ui.emulator.rewind.EdgeSpacingDecorator
import me.magnum.melonds.ui.emulator.rewind.RewindSaveStateAdapter
import me.magnum.melonds.ui.emulator.rewind.model.RewindWindow
import me.magnum.melonds.ui.emulator.ui.AchievementListDialog
import me.magnum.melonds.ui.emulator.ui.AchievementUpdatesUi
import me.magnum.melonds.ui.emulator.ui.PendingSubmissionsDialog
import me.magnum.melonds.ui.layouteditor.model.LayoutTarget
import me.magnum.melonds.ui.menu.GameData
import me.magnum.melonds.ui.menu.MenuPanel
import me.magnum.melonds.ui.theme.MelonTheme
import java.text.DateFormat
import java.util.Date
import javax.inject.Inject
import kotlin.time.Duration.Companion.seconds

@AndroidEntryPoint
class EmulatorActivity : AppCompatActivity() {
    companion object {
        const val KEY_ROM = "rom"
        const val KEY_PATH = "PATH"
        const val KEY_URI = "uri"
        const val KEY_BOOT_FIRMWARE_CONSOLE = "boot_firmware_console"
        const val KEY_BOOT_FIRMWARE_ONLY = "boot_firmware_only"

        /** Where a game starts this one time: the slot of a state, or [START_OVER]. Without it, the game goes on where it was left. */
        const val KEY_START = "start"
        const val START_OVER = -1

        fun getRomEmulatorActivityIntent(context: Context, rom: Rom, start: Int? = null): Intent {
            return Intent(context, EmulatorActivity::class.java).apply {
                putExtra(KEY_ROM, RomParcelable(rom))
                if (start != null) putExtra(KEY_START, start)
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
    internal val viewModel: EmulatorViewModel by viewModels(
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
    private val playCost = PlayCost()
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
    // The open menu keeps the game paused in the meantime.
    internal val menuResults = EmulatorResults(this) { menu?.it() }

    internal fun applySettings() {
        viewModel.onSettingsChanged()
        setupSustainedPerformanceMode()
        setupFpsCounter()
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
        frameRenderCoordinator = FrameRenderCoordinator(SceneCamera(this))
        viewModel.takeScene = frameRenderCoordinator::takeScene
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
            lifecycle.repeatOnLifecycle(Lifecycle.State.RESUMED) {
                while (true) {
                    playCost.add(withContext(Dispatchers.IO) { PlayCost.read(applicationContext) })
                    delay(1.seconds)
                }
            }
        }
        lifecycleScope.launch {
            lifecycle.repeatOnLifecycle(Lifecycle.State.STARTED) {
                viewModel.toastEvent.collectLatest {
                    val (message, duration) = when (it) {
                        ToastEvent.GbaLoadFailed -> R.string.error_load_gba_rom to Toast.LENGTH_SHORT
                        ToastEvent.PackNotInstalled -> R.string.hd_pack_not_installed to Toast.LENGTH_LONG
                        ToastEvent.Continued -> R.string.continued_where_left_off to Toast.LENGTH_SHORT
                        ToastEvent.CouldNotContinue -> R.string.could_not_continue to Toast.LENGTH_LONG
                        ToastEvent.StateDoesNotFit -> R.string.state_does_not_fit to Toast.LENGTH_LONG
                        ToastEvent.QuickSaveSuccessful -> R.string.saved to Toast.LENGTH_SHORT
                        ToastEvent.QuickLoadSuccessful -> R.string.loaded to Toast.LENGTH_SHORT
                        ToastEvent.RewindNotEnabled -> R.string.rewind_not_enabled to Toast.LENGTH_SHORT
                        ToastEvent.NothingToRewind -> R.string.nothing_to_rewind to Toast.LENGTH_SHORT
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
                        EmulatorUiEvent.ShowPauseMenu -> showMenu()
                        is EmulatorUiEvent.ShowRewindWindow -> showRewindWindow(it.rewindWindow)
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
                        is EmulatorState.SaveFileChanged -> {
                            showLoadingState()
                            showSaveFileChangedDialog(it)
                        }
                        is EmulatorState.CrashedLastTime -> {
                            showLoadingState()
                            showCrashedLastTimeDialog(it)
                        }
                        EmulatorState.Stopping -> { /* The last picture stays until the activity closes */ }
                        is EmulatorState.RunningRom,
                        is EmulatorState.RunningFirmware -> {
                            setupSustainedPerformanceMode()
                            setupFpsCounter()
                            binding.textLoading.isGone = true
                            binding.viewLayoutControls.isVisible = true
                            backPressedCallback.isEnabled = true
                            game = if (it is EmulatorState.RunningRom) {
                                try {
                                    gameData.profiles.identify(this@EmulatorActivity, it.rom)
                                } catch (cancel: CancellationException) {
                                    throw cancel
                                } catch (_: Exception) {
                                    Toast.makeText(this@EmulatorActivity, "Game profile unavailable", Toast.LENGTH_SHORT).show()
                                    null
                                }
                            } else null
                            applyProfile()
                            // The pages of the menu need to know which game this is.
                            mountMenu()
                            rememberLetters()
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
        frameRenderCoordinator.addSurface(binding.surfaceMain, last = true)
    }

    @Inject lateinit var gameData: GameData
    internal var game: GameIdentity? = null
        private set
    private var restoreSwap = false

    internal fun applyProfile() {
        releaseStylus()
        if (restoreSwap) followed = firstScreen else followProfile()
        restoreSwap = false
        applyControls()
        applyGraphics()
    }

    private fun profile() = game?.key?.let { runCatching { gameData.profiles.read(this, it) }.getOrNull() }

    /** The library shows what the app can do with the letters of a game, but only the running game tells. */
    private suspend fun rememberLetters() {
        val key = game?.key ?: return
        while (MelonEmulator.getKnownLetters() < 0) delay(1.seconds)
        gameData.profiles.saveLetters(this, key, MelonEmulator.getKnownLetters())
    }

    internal fun applyControls() {
        // This cancels an existing stroke before it arms the steering again.
        melonTouchHandler.pens.profile = profile()
    }

    internal fun applyGraphics(original: Boolean = false) {
        val choice = GraphicsChoice.from(profile(), supportsScaled3D(), game?.widescreen)
        viewModel.setGraphics(choice.copy(original = original))
        arrange(choice)
    }

    internal val panels by lazy { ThorSettings(this) }
    private val hasLargeScreen get() = panels.enabled && !hasPeer && panels.one.kind == OnePanel.Kind.LARGE
    /** What the profile of a game says about the order of its screens. One large screen has a choice of its own. */
    internal val firstScreen get() = if (hasLargeScreen) Field.large else Field.layout
    private var followed: Field? = null

    private fun followProfile() {
        followed = firstScreen
        if (screensSwapped != (profile()?.get(firstScreen) == 1)) swapScreen()
    }

    /** Puts the pictures where the settings for all games and the profile of this one want them. */
    internal fun arrange(choice: GraphicsChoice = GraphicsChoice.from(profile(), supportsScaled3D(), game?.widescreen)) {
        val quarters = if (hasPeer || !panels.enabled) 0 else profile()?.get(Field.turn) ?: 0
        binding.viewLayoutControls.configurePanels(panels, hostUpper, quarters,
            wide = choice.wide || choice.wideView != null, sides = choice.wideWorld)
        hostUpper?.let { presentation?.layoutView?.configurePanels(panels, !it) }
        melonTouchHandler.quarters = quarters
        if (followed != null && followed != firstScreen) followProfile()
    }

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

    internal fun updateDisplays(force: Boolean = false) {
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
                    // Whatever the reason is, the game goes on with both screens on this panel.
                    CrashReport.problem("The second panel is not available", error)
                    detachPeer()
                }
            }
        }
        hostUpper = if (presentation == null) null else route.hostUpper
        if (panels.enabled && (force || !panelsConfigured || previous !== presentation || previousRole != hostUpper)) {
            panelsConfigured = true
            releaseStylus()
            arrange()
            mainScreenRenderer.setBackground(RuntimeBackground.None)
            presentation?.updateBackground(RuntimeBackground.None)
        }
        // Thor viewports use the actual laid-out windows, independent of the upstream layout editor.
        viewModel.setConnectedDisplays(deviceLayoutDisplayMapper.mapDisplaysToLayoutDisplays(host, null))
        if (force || previous !== presentation || previousRole != hostUpper) mountMenu()
        if (route.identify && !activeOverlays.hasActiveOverlays() && viewModel.emulatorState.value.isRunning()) {
            identifyPanels()
        }
    }

    private var panelsConfigured = false

    internal fun identifyPanels() {
        if (identification != null || !started) return
        detachPeer()
        hostUpper = null
        arrange()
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

    internal fun startCalibration() {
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
                    mountMenu()
                    arrange()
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
                        // An open menu belongs to the game before.
                        closeMenu {
                            setIntent(intent)
                            viewModel.relaunchWithNewArgs(launchArgs)
                        }
                    }
                    .setNegativeButton(R.string.no) { dialog, _ ->
                        dialog.cancel()
                    }
                    .setOnDismissListener {
                        activeOverlays.removeActiveOverlay(EmulatorOverlay.SWITCH_NEW_ROM_DIALOG)
                    }
                    .setOnCancelListener {
                        if (menu == null) viewModel.resumeEmulator()
                    }
                    .show()
        }
    }

    override fun onResume() {
        super.onResume()
        viewModel.isOnScreen = true
        frameRenderCoordinator.frameSamples.reset()
        playCost.reset()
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
        if (!hasFocus) menu?.letGo()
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

    internal fun swapScreen() {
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
            binding.viewLayoutControls.quarters,
            binding.viewLayoutControls.hasCorner,
        )
    }

    private var controls: ControllerConfiguration? = null

    private fun setupInputHandling(controllerConfiguration: ControllerConfiguration) {
        controls = controllerConfiguration
        nativeInputListener = InputProcessor(controllerConfiguration, melonTouchHandler, frontendInputHandler)
    }

    private fun handleBackPressed() {
        if (menu != null) {
            closeMenu(viewModel::resumeEmulator)
        } else if (isRewindWindowOpen()) {
            closeRewindWindow()
        } else {
            viewModel.pauseEmulator(true)
        }
    }

    private var menu: EmulatorMenu? = null
    /** Keys that went down while the menu was open. The game must not see them, not even after the menu has closed. */
    private val menuKeys = mutableSetOf<Int>()

    internal fun mountMenu() {
        val menu = menu ?: return
        presentation?.setPauseOverlayVisibility(true, dim = false)
        menu.mount(presentation?.takeIf { hostUpper == true }?.let { MenuPanel(it.context, it::setMenu) }, share = !hasPeer)
    }

    /** The picture of the whole panel goes to [place] while the menu needs the rest. Null brings it back. */
    internal fun shrinkPicture(place: Rect?) {
        mainScreenRenderer.miniature = place
        // These have their place on the full size: the cursor, the buttons on the screen and the speed display.
        for (view in listOf(binding.viewLayoutControls, binding.textFps)) view.alpha = if (place == null) 1f else 0f
    }

    private fun showMenu() {
        if (menu != null) return
        activeOverlays.addActiveOverlay(EmulatorOverlay.PAUSE_MENU)
        menu = EmulatorMenu(this)
        mountMenu()
    }

    /** Closes the menu and then does [next], for example go on with the game. */
    internal fun closeMenu(next: () -> Unit) {
        frameRenderCoordinator.frameSamples.reset()
        playCost.reset()
        menu?.close()
        menu = null
        activeOverlays.removeActiveOverlay(EmulatorOverlay.PAUSE_MENU)
        next()
    }

    internal suspend fun takeScene() = frameRenderCoordinator.takeScene()

    internal val hasPeer get() = presentation != null
    internal val canUseTwoPanels get() = secondaryDisplaySelector.candidates(this).isNotEmpty()
    internal val screensSwapped get() = binding.viewLayoutControls.areScreensSwapped()

    internal fun widescreenStatus() =
        viewModel.widescreenStatus(mainScreenRenderer.sidesVisible || presentation?.sidesVisible == true,
            if (hasPeer) "upper" else if (hasLargeScreen) "large" else null)

    internal fun graphicsSummary(): String {
        val current = viewModel.runtimeRendererConfiguration.value ?: return "Waiting for the renderer"
        val sample = frameRenderCoordinator.frameSamples.snapshot()
        val picture = listOfNotNull(
            "${if (current.usesGl) "OpenGL" else "Software"} ${current.resolutionScaling}×",
            viewModel.currentFps.value?.let { "$it frames per second" },
            if (sample == null || sample.count < 30) null else "95%% drawn within %.1f ms".format(sample.p95Millis),
        ).joinToString("  ·  ")
        val pack = viewModel.packCounts?.takeIf { !viewModel.showingOriginal }?.let {
            "${viewModel.packName}: ${it.textures} of ${it.seen} textures replaced" +
                if (it.letters > 0) ", ${it.letters} letters" else ""
        }
        val letters = MelonEmulator.getDrawnLetters()
        return listOfNotNull(
            picture,
            playCost.summary(),
            pack,
            if (letters > 0) "${viewModel.letterLook} letters: $letters on the screens" else null,
        ).joinToString("\n")
    }

    private fun disableScreenTimeOut() {
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
    }

    private fun enableScreenTimeOut() {
        window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        val code = event.keyCode
        val down = event.action == KeyEvent.ACTION_DOWN
        if (event.action == KeyEvent.ACTION_UP && menuKeys.remove(code)) {
            menu?.onKeyUp(code)
            return true
        }
        if (down && event.repeatCount == 0) menuKeys.remove(code)
        menu?.let { menu ->
            if (code == KeyEvent.KEYCODE_VOLUME_UP || code == KeyEvent.KEYCODE_VOLUME_DOWN ||
                code == KeyEvent.KEYCODE_VOLUME_MUTE) return super.dispatchKeyEvent(event)
            if (down) {
                menuKeys.add(code)
                // The button that opens the menu closes it too.
                val closes = event.repeatCount == 0 && controls?.keyToInput(code) == Input.PAUSE
                if (closes) closeMenu(viewModel::resumeEmulator) else menu.onKey(code, event.repeatCount > 0)
            }
            return true
        }
        if (code in menuKeys) return true
        if (!activeOverlays.hasActiveOverlays() && ::nativeInputListener.isInitialized && nativeInputListener.onKeyEvent(event))
            return true

        return super.dispatchKeyEvent(event)
    }

    override fun dispatchGenericMotionEvent(event: MotionEvent): Boolean {
        menu?.let {
            if (event.isFromSource(android.view.InputDevice.SOURCE_CLASS_JOYSTICK)) {
                it.onMotion(event)
                return true
            }
        }
        if (!activeOverlays.hasActiveOverlays() && ::nativeInputListener.isInitialized && nativeInputListener.onMotionEvent(event))
            return true

        return super.dispatchGenericMotionEvent(event)
    }

    private fun isRewindWindowOpen(): Boolean {
        return binding.root.currentState == R.id.rewind_visible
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

    private fun showSaveFileChangedDialog(question: EmulatorState.SaveFileChanged) {
        val left = describe(question.left)
        val (missing, changed) = if (question.picked) R.string.state_save_missing_message to R.string.state_save_changed_message
            else R.string.save_file_missing_message to R.string.save_file_changed_message
        val message = if (question.saved == null) getString(missing, left) else getString(changed, left, describe(question.saved))
        if (question.picked) {
            askWhetherToContinue(R.string.save_file_changed, message, first = R.string.cancel to null,
                second = R.string.play_from_here to true, question.answer)
        } else {
            askWhetherToContinue(R.string.save_file_changed, message, first = R.string.use_save_file to false,
                second = R.string.continue_game to true, question.answer)
        }
    }

    private fun showCrashedLastTimeDialog(question: EmulatorState.CrashedLastTime) {
        val message = getString(R.string.crashed_last_time_message, describe(question.left))
        askWhetherToContinue(R.string.crashed_last_time, message, first = R.string.continue_game to true,
            second = R.string.start_over to false, question.answer)
    }

    private fun describe(date: Date?) = date?.let(DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.SHORT)::format) ?: "?"

    /** A pad starts on [first], so that has to be the answer that replaces nothing. */
    private fun askWhetherToContinue(title: Int, message: String, first: Pair<Int, Boolean?>, second: Pair<Int, Boolean?>, answer: (Boolean?) -> Unit) {
        activeOverlays.addActiveOverlay(EmulatorOverlay.CONTINUE_DIALOG)
        AlertDialog.Builder(this)
            .setTitle(title)
            .setMessage(message)
            .setPositiveButton(first.first) { _, _ -> answer(first.second) }
            .setNegativeButton(second.first) { _, _ -> answer(second.second) }
            .setOnCancelListener { answer(null) }
            .setOnDismissListener { activeOverlays.removeActiveOverlay(EmulatorOverlay.CONTINUE_DIALOG) }
            .show()
            .apply { setCanceledOnTouchOutside(false) }
            .getButton(AlertDialog.BUTTON_POSITIVE).apply {
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) isFocusedByDefault = true
                requestFocus()
            }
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
        viewModel.isOnScreen = false
        enableScreenTimeOut()
        choreographerFrameRenderer.stopRendering()
        viewModel.pauseEmulator(false)
        if (viewModel.onLeftScreen() || isFinishing) SavingReceiver.keepAppAlive(this)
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
        menu?.close()
        menu = null
        detachPeer()
        super.onDestroy()
        viewModel.takeScene = null
        frameRenderCoordinator.stop()
    }
}