package me.magnum.melonds.ui.emulator

import android.graphics.Bitmap
import android.net.Uri
import androidx.lifecycle.SavedStateHandle
import androidx.lifecycle.ViewModel
import androidx.lifecycle.viewModelScope
import dagger.hilt.android.lifecycle.HiltViewModel
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.async
import kotlinx.coroutines.awaitCancellation
import kotlinx.coroutines.cancel
import kotlinx.coroutines.channels.BufferOverflow
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.SharingStarted
import kotlinx.coroutines.flow.asSharedFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.flow.emitAll
import kotlinx.coroutines.flow.filter
import kotlinx.coroutines.flow.filterNotNull
import kotlinx.coroutines.flow.firstOrNull
import kotlinx.coroutines.flow.flatMapLatest
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.flow.onCompletion
import kotlinx.coroutines.flow.shareIn
import kotlinx.coroutines.flow.take
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeoutOrNull
import me.magnum.melonds.MelonEmulator
import me.magnum.melonds.common.romprocessors.RomFileProcessorFactory
import me.magnum.melonds.common.runtime.ScreenshotFrameBufferProvider
import me.magnum.melonds.domain.model.Cheat
import me.magnum.melonds.domain.model.ConsoleType
import me.magnum.melonds.domain.model.FpsCounterPosition
import me.magnum.melonds.domain.model.RomInfo
import me.magnum.melonds.domain.model.RuntimeBackground
import me.magnum.melonds.domain.model.SaveStateSlot
import me.magnum.melonds.domain.model.emulator.EmulatorEvent
import me.magnum.melonds.domain.model.emulator.EmulatorSessionUpdateAction
import me.magnum.melonds.domain.model.emulator.FirmwareLaunchResult
import me.magnum.melonds.domain.model.emulator.RomLaunchResult
import me.magnum.melonds.domain.model.layout.BackgroundMode
import me.magnum.melonds.domain.model.layout.Insets
import me.magnum.melonds.domain.model.layout.LayoutConfiguration
import me.magnum.melonds.domain.model.layout.LayoutDisplayPair
import me.magnum.melonds.domain.model.layout.ScreenFold
import me.magnum.melonds.domain.model.retroachievements.GameAchievementData
import me.magnum.melonds.domain.model.retroachievements.RAEvent
import me.magnum.melonds.domain.model.retroachievements.RASimpleAchievement
import me.magnum.melonds.domain.model.retroachievements.RASimpleLeaderboard
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.domain.model.ui.Orientation
import me.magnum.melonds.domain.repositories.BackgroundRepository
import me.magnum.melonds.domain.repositories.CheatsRepository
import me.magnum.melonds.domain.repositories.LayoutsRepository
import me.magnum.melonds.domain.repositories.RetroAchievementsRepository
import me.magnum.melonds.domain.repositories.RomsRepository
import me.magnum.melonds.domain.repositories.SaveStatesRepository
import me.magnum.melonds.domain.repositories.SettingsRepository
import me.magnum.melonds.domain.services.EmulatorManager
import me.magnum.melonds.impl.SceneStore
import me.magnum.melonds.impl.emulator.EmulatorSession
import me.magnum.melonds.impl.layout.UILayoutProvider
import me.magnum.melonds.impl.system.CrashWatch
import me.magnum.melonds.packs.ActivePack
import me.magnum.melonds.packs.PackRef
import me.magnum.melonds.packs.PackStore
import me.magnum.melonds.profiles.Field
import me.magnum.melonds.profiles.GraphicsChoice
import me.magnum.melonds.profiles.WideView
import me.magnum.melonds.ui.emulator.component.RetroAchievementsSubmissionHandler
import me.magnum.melonds.ui.emulator.exceptions.SaveSlotLoadException
import me.magnum.melonds.ui.emulator.model.EmulatorState
import me.magnum.melonds.ui.emulator.model.EmulatorUiEvent
import me.magnum.melonds.ui.emulator.model.LaunchArgs
import me.magnum.melonds.ui.emulator.model.RAEventUi
import me.magnum.melonds.ui.emulator.model.RAIntegrationEvent
import me.magnum.melonds.ui.emulator.model.RumbleEvent
import me.magnum.melonds.ui.emulator.model.RuntimeInputLayoutConfiguration
import me.magnum.melonds.ui.emulator.model.RuntimeRendererConfiguration
import me.magnum.melonds.ui.emulator.model.ToastEvent
import me.magnum.melonds.ui.emulator.rewind.model.RewindSaveState
import me.magnum.melonds.utils.EventSharedFlow
import java.util.Date
import java.util.UUID
import javax.inject.Inject
import kotlin.coroutines.CoroutineContext
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.math.roundToInt
import kotlin.time.Duration.Companion.milliseconds
import kotlin.time.Duration.Companion.minutes
import kotlin.time.Duration.Companion.seconds

@OptIn(ExperimentalCoroutinesApi::class)
@HiltViewModel
class EmulatorViewModel @Inject constructor(
    private val settingsRepository: SettingsRepository,
    private val romsRepository: RomsRepository,
    private val cheatsRepository: CheatsRepository,
    private val retroAchievementsRepository: RetroAchievementsRepository,
    private val romFileProcessorFactory: RomFileProcessorFactory,
    private val layoutsRepository: LayoutsRepository,
    private val backgroundsRepository: BackgroundRepository,
    private val saveStatesRepository: SaveStatesRepository,
    private val scenes: SceneStore,
    private val crashWatch: CrashWatch,
    private val screenshotFrameBufferProvider: ScreenshotFrameBufferProvider,
    private val uiLayoutProvider: UILayoutProvider,
    private val emulatorManager: EmulatorManager,
    private val emulatorSession: EmulatorSession,
    private val packs: PackStore,
    private val retroAchievementsSubmissionHandler: RetroAchievementsSubmissionHandler,
    private val savedStateHandle: SavedStateHandle,
) : ViewModel() {

    private val sessionCoroutineScope = EmulatorSessionCoroutineScope()
    private var raSessionJob: Job? = null

    private val _emulatorState = MutableStateFlow<EmulatorState>(EmulatorState.Uninitialized)
    val emulatorState = _emulatorState.asStateFlow()

    private val _layout = MutableStateFlow<LayoutConfiguration?>(null)

    private val _currentLayout = uiLayoutProvider.currentLayout.shareIn(viewModelScope, SharingStarted.Lazily)

    private val _runtimeLayout = MutableStateFlow<RuntimeInputLayoutConfiguration?>(null)
    val runtimeLayout = _runtimeLayout.asStateFlow()

    val controllerConfiguration = settingsRepository.observeControllerConfiguration()

    private val _runtimeRendererConfiguration = MutableStateFlow<RuntimeRendererConfiguration?>(null)
    val runtimeRendererConfiguration = _runtimeRendererConfiguration.asStateFlow()

    private val _mainScreenBackground = MutableStateFlow(RuntimeBackground.None)
    val mainScreenBackground = _mainScreenBackground.asStateFlow()

    private val _secondaryScreenBackground = MutableStateFlow(RuntimeBackground.None)
    val secondaryScreenBackground = _secondaryScreenBackground.asStateFlow()

    private val _rumbleEvent = MutableSharedFlow<RumbleEvent>(extraBufferCapacity = 100, onBufferOverflow = BufferOverflow.DROP_OLDEST)
    val rumbleEvent = _rumbleEvent.asSharedFlow()

    private val _achievementsEvent = MutableSharedFlow<RAEventUi>(extraBufferCapacity = 100, onBufferOverflow = BufferOverflow.SUSPEND)
    val achievementsEvent = _achievementsEvent.asSharedFlow()

    private val _currentFps = MutableStateFlow<Int?>(null)
    val currentFps = _currentFps.asStateFlow()

    private val _toastEvent = EventSharedFlow<ToastEvent>()
    val toastEvent = _toastEvent.asSharedFlow()

    private val _raIntegrationEvent = EventSharedFlow<RAIntegrationEvent>()
    val integrationEvent = _raIntegrationEvent.asSharedFlow()

    val pendingSubmissionsSummary = retroAchievementsSubmissionHandler.getPendingSubmissionsSummaryFlow()

    private val _uiEvent = EventSharedFlow<EmulatorUiEvent>()
    val uiEvent = _uiEvent.asSharedFlow()

    init {
        viewModelScope.launch {
            _layout.filterNotNull().collect {
                uiLayoutProvider.setCurrentLayoutConfiguration(it)
            }
        }

        val launchArgs = LaunchArgs.fromSavedStateHandle(savedStateHandle)
        if (launchArgs != null) {
            launchEmulator(launchArgs)
        } else {
            _uiEvent.tryEmit(EmulatorUiEvent.CloseEmulator)
        }
    }

    fun relaunchWithNewArgs(args: LaunchArgs) {
        args.store(savedStateHandle)
        viewModelScope.launch {
            if (_emulatorState.value.isRunning()) {
                endGame()
                _achievementsEvent.tryEmit(RAEventUi.Reset)
                screenshotFrameBufferProvider.clearBuffer()
            }
            launchEmulator(args)
        }
    }

    fun onRomLaunchValidated(rom: Rom) {
        viewModelScope.launch {
            launchAlone { launchRom(rom) }
        }
    }

    fun onFirmwareLaunchValidated(consoleType: ConsoleType) {
        viewModelScope.launch {
            launchFirmware(consoleType)
        }
    }

    private fun launchEmulator(args: LaunchArgs) {
        when (args) {
            is LaunchArgs.RomObject -> loadRom(args.rom)
            is LaunchArgs.RomUri -> loadRom(args.uri)
            is LaunchArgs.RomPath -> loadRom(args.path)
            is LaunchArgs.Firmware -> _emulatorState.value = EmulatorState.ValidatingFirmware(args.consoleType)
        }
    }

    private fun loadRom(rom: Rom) {
        viewModelScope.launch {
            resetEmulatorState(EmulatorState.LoadingRom)
            sessionCoroutineScope.launch {
                _emulatorState.value = EmulatorState.ValidatingRom(rom)
            }
        }
    }

    private fun loadRom(romUri: Uri) {
        viewModelScope.launch {
            resetEmulatorState(EmulatorState.LoadingRom)
            sessionCoroutineScope.launch {
                val rom = romsRepository.getRomAtUri(romUri)
                if (rom != null) {
                    _emulatorState.value = EmulatorState.ValidatingRom(rom)
                } else {
                    _emulatorState.value = EmulatorState.RomNotFoundError(romUri.toString())
                }
            }
        }
    }

    private fun loadRom(romPath: String) {
        viewModelScope.launch {
            resetEmulatorState(EmulatorState.LoadingRom)
            sessionCoroutineScope.launch {
                val rom = romsRepository.getRomAtPath(romPath)
                if (rom != null) {
                    _emulatorState.value = EmulatorState.ValidatingRom(rom)
                } else {
                    _emulatorState.value = EmulatorState.RomNotFoundError(romPath)
                }
            }
        }
    }

    companion object {
        /** The emulator exists once, but Android can open a new activity before it closes the old one. */
        private val launchLock = Mutex()
        private var launched: EmulatorViewModel? = null

        /** The last of the things to save, which wait for each other. It can still be going on. */
        private var saving: Job? = null

        /** Not forever, because the storage could hang. */
        suspend fun waitForSaving() = withTimeoutOrNull(5.seconds) { saving?.join() }
    }

    /** Waits until the activity before has saved and stopped its game. */
    private suspend fun launchAlone(launch: suspend () -> Unit) = launchLock.withLock {
        // Somebody has pressed Stop while it was waiting.
        if (_emulatorState.value == EmulatorState.Stopping) return@withLock
        launched?.takeIf { it !== this }?.endGame()
        launched = this
        // An activity that is already closed may have left a state on its way to a slow folder.
        waitForSaving()
        launch()
    }

    /** Set by the activity. */
    var isOnScreen = false

    /** For a game that is about to start. If the app has left the screen since then, the game waits there. */
    private suspend fun followScreen() = if (isOnScreen) emulatorManager.resumeEmulator() else emulatorManager.pauseEmulator()

    private suspend fun launchRom(rom: Rom) = coroutineScope {
        startEmulatorSession(EmulatorSession.SessionType.RomSession(rom))
        startObservingMainScreenBackground()
        startObservingSecondaryScreenBackground()
        startObservingRuntimeInputLayoutConfiguration()
        startObservingRendererConfiguration()
        startObservingEmulatorEvents()
        startObservingAchievementEvents()
        startObservingLayoutForRom(rom)
        startRetroAchievementsSession(rom)

        val start = savedStateHandle.get<Any>(EmulatorActivity.KEY_START) as? Int
        // In a folder with many files the search takes a moment, so it runs while the game loads.
        val place = async { findPlace(rom, start) }
        val cheats = getRomInfo(rom)?.let { getRomEnabledCheats(it) } ?: emptyList()
        val result = emulatorManager.loadRom(rom, cheats)
        when (result) {
            is RomLaunchResult.LaunchFailedRomNotFound,
            is RomLaunchResult.LaunchFailedRomNotSupported,
            is RomLaunchResult.LaunchFailedSramProblem,
            is RomLaunchResult.LaunchFailed -> {
                _emulatorState.value = EmulatorState.RomLoadError
            }
            is RomLaunchResult.LaunchSuccessful -> {
                if (!result.isGbaLoadSuccessful) {
                    _toastEvent.tryEmit(ToastEvent.GbaLoadFailed)
                }
                val started = if (start == null || start == EmulatorActivity.START_OVER) startRom(rom, place.await())
                    else startRomAt(rom, place.await())
                if (started) {
                    // That was for one start. If Android ends the app and brings it back, the game goes on where it was left.
                    savedStateHandle.remove<Any>(EmulatorActivity.KEY_START)
                    romsRepository.setRomLastPlayed(rom, Date())
                    _emulatorState.value = EmulatorState.RunningRom(rom)
                    startTrackingFps()
                    startTrackingPlayTime(rom)
                } else {
                    stopEmulatorAndExit()
                }
            }
        }
    }

    // The place where a game was left is a state of its own. It is saved when the game ends or the app leaves the
    // screen, and the next start goes on from there.

    private class Place(val state: Uri, val date: Date?)

    /** Hardcore mode allows no states. A DSi game also changes the internal storage, which a state does not hold. */
    private fun canStartAtState(rom: Rom) = canLoadStates &&
        (rom.config.runtimeConsoleType.targetConsoleType ?: settingsRepository.getDefaultConsoleType()) == ConsoleType.DS

    private fun canContinue(rom: Rom) = settingsRepository.isContinueWhereLeftOffEnabled() && canStartAtState(rom)

    /** The state in the slot [start], or the place where the game was left if the user has not picked anything. */
    private suspend fun findPlace(rom: Rom, start: Int?): Place? {
        if (start == EmulatorActivity.START_OVER || !(if (start == null) canContinue(rom) else canStartAtState(rom))) return null
        return onDisk {
            val slot = if (start == null) saveStatesRepository.getRomLeftOffSlot(rom)
                else saveStatesRepository.getRomSaveStates(rom).find { it.slot == start }
            if (slot?.exists == true) Place(saveStatesRepository.getRomSaveStateUri(rom, slot), slot.lastUsedDate) else null
        }
    }

    /** Starts the loaded game, at [place] if that still belongs to it. False if the user wants to leave it as it is. */
    private suspend fun startRom(rom: Rom, place: Place?): Boolean {
        if (place == null) {
            followScreen()
            emulatorManager.startRom(null)
            return true
        }

        val fit = emulatorManager.compareState(place.state)
        val crashed = onDisk { crashWatch.hasCrashed(rom) } == true
        val continues = when {
            fit == MelonEmulator.StateFit.NONE -> false
            crashed && !(ask { EmulatorState.CrashedLastTime(place.date, it) } ?: return false) -> false
            fit == MelonEmulator.StateFit.SAME_SAVE -> true
            else -> {
                // A state brings its own copy of the save file along, and this is another one.
                val saved = emulatorManager.getSaveFileDate(rom)
                ask { EmulatorState.SaveFileChanged(place.date, saved, it) } ?: return false
            }
        }
        onDisk { if (continues) crashWatch.begin(rom) else crashWatch.end() }
        followScreen()
        val started = emulatorManager.startRom(if (continues) place.state else null)

        if (fit == MelonEmulator.StateFit.NONE || !started) {
            _toastEvent.tryEmit(ToastEvent.CouldNotContinue)
        } else if (continues) {
            _toastEvent.tryEmit(ToastEvent.Continued)
        }
        if (continues) sessionCoroutineScope.launch {
            delay(3.seconds)
            onDisk { crashWatch.end() }
        }
        return true
    }

    /**
     * Starts the loaded game at a [state] that the user has picked. If that does not work, the game does not start at all:
     * from the beginning, it would lose the place where it was left.
     */
    private suspend fun startRomAt(rom: Rom, state: Place?): Boolean {
        val fit = if (state == null) MelonEmulator.StateFit.NONE else emulatorManager.compareState(state.state)
        if (state != null && fit != MelonEmulator.StateFit.NONE) {
            if (fit == MelonEmulator.StateFit.OTHER_SAVE) {
                val saved = emulatorManager.getSaveFileDate(rom)
                if (ask { EmulatorState.SaveFileChanged(state.date, saved, it, picked = true) } != true) return false
            }
            followScreen()
            if (emulatorManager.startRom(state.state)) return true
        }
        _toastEvent.tryEmit(ToastEvent.StateDoesNotFit)
        return false
    }

    /** Waits for the user's answer to [question], whether to go on where the game was left. Null is neither. */
    private suspend fun ask(question: ((Boolean?) -> Unit) -> EmulatorState): Boolean? {
        val answer = CompletableDeferred<Boolean?>()
        _emulatorState.value = question { answer.complete(it) }
        return answer.await().also { _emulatorState.value = EmulatorState.LoadingRom }
    }

    /** From now on Android can end the app at any time. True if something is being saved. */
    fun onLeftScreen(): Boolean {
        if (!_emulatorState.value.isRunning()) return false
        save(runningRom)
        return true
    }

    /** Saves the place and stops the game. From the first line on nothing can open the menu any more. */
    private suspend fun endGame() {
        val state = _emulatorState.value
        _emulatorState.value = EmulatorState.Stopping
        if (state.isRunning()) emulatorManager.pauseEmulator()
        if (state is EmulatorState.RunningRom) save(state.rom)
        savingGame?.join()
        emulatorManager.stopEmulator()
    }

    /** Copies what the game shows. The activity offers this for as long as it can draw. */
    @Volatile var takeScene: (suspend () -> Bitmap?)? = null

    /** Saves the place in [rom], and before that what the game itself has saved. */
    private fun save(rom: Rom?) {
        val place = rom?.takeIf(::canContinue)
        var scene: Bitmap? = null
        var placeSaved = false
        savingGame = saveInOrder {
            if (rom != null) scene = takeScene?.invoke()
            // The picture takes one more frame. The files come after it, so that they agree with each other.
            val picture = if (place != null) takePicture() else null
            onDisk { emulatorManager.writeSaveFiles() }
            if (place != null) placeSaved = savePlace(place, picture)
        }
        if (rom != null) saveInOrder {
            scene?.let {
                onDisk {
                    scenes.save(rom, it)
                    if (placeSaved) saveStatesRepository.setRomSaveStateScene(rom, leftOff, it)
                }
            }
            scenes.tell(rom)
        }
        // The game can end before this is done. Only the next start waits for it.
        if (place != null) saveInOrder { onDisk { saveStatesRepository.deliverRomLeftOffState(place) } }
    }

    private val leftOff = SaveStateSlot(SaveStateSlot.LEFT_OFF_SLOT, true, null, null)

    private suspend fun savePlace(rom: Rom, picture: Bitmap?): Boolean {
        val saved = onDisk { saveStatesRepository.saveRomLeftOffState(rom, emulatorManager::saveState) }
        onDisk {
            crashWatch.end()
            if (saved == true) {
                saveStatesRepository.deleteRomSaveStateScreenshot(rom, leftOff)
                if (picture != null) saveStatesRepository.setRomSaveStateScreenshot(rom, leftOff, picture)
            }
        }
        if (saved != true) _toastEvent.tryEmit(ToastEvent.StateSaveFailed)
        return saved == true
    }

    private fun forgetPlace(rom: Rom) {
        if (canContinue(rom)) saveInOrder {
            onDisk { saveStatesRepository.deleteRomSaveState(rom, saveStatesRepository.getRomLeftOffSlot(rom)) }
        }
    }

    private val savingScope = CoroutineScope(SupervisorJob() + Dispatchers.Default)

    /** The last thing to save that needs the running game. */
    private var savingGame: Job? = null

    /**
     * One [work] follows the other, and each runs to its end, even if Android closes the activity in the meantime.
     * None may need the main thread, because that waits for them in [onCleared].
     */
    private fun saveInOrder(work: suspend () -> Unit): Job {
        val before = saving
        return savingScope.launch {
            before?.join()
            work()
        }.also { saving = it }
    }

    /** The user chooses the folder of the states, so much can go wrong there. A game has to start and end all the same. */
    private suspend fun <T> onDisk(work: suspend () -> T): T? = withContext(Dispatchers.IO) {
        try {
            work()
        } catch (cancel: CancellationException) {
            throw cancel
        } catch (_: Exception) {
            null
        }
    }

    private fun launchFirmware(consoleType: ConsoleType) {
        viewModelScope.launch {
            resetEmulatorState(EmulatorState.LoadingFirmware)
            startEmulatorSession(EmulatorSession.SessionType.FirmwareSession(consoleType))
            sessionCoroutineScope.launch {
                startObservingMainScreenBackground()
                startObservingSecondaryScreenBackground()
                startObservingRuntimeInputLayoutConfiguration()
                startObservingRendererConfiguration()
                startObservingLayoutForFirmware()
                startObservingEmulatorEvents()

                launchAlone {
                    followScreen()
                    val result = emulatorManager.loadFirmware(consoleType)
                    when (result) {
                        is FirmwareLaunchResult.LaunchFailed -> {
                            _emulatorState.value = EmulatorState.FirmwareLoadError(result.reason)
                        }
                        FirmwareLaunchResult.LaunchSuccessful -> {
                            _emulatorState.value = EmulatorState.RunningFirmware(consoleType)
                            startTrackingFps()
                        }
                    }
                }
            }
        }
    }

    fun setSystemOrientation(orientation: Orientation) {
        uiLayoutProvider.updateCurrentOrientation(orientation)
    }

    fun setUiSize(width: Int, height: Int) {
        uiLayoutProvider.updateUiSize(width, height)
    }

    fun setUiInsets(insets: Insets) {
        uiLayoutProvider.updateUiInsets(insets)
    }

    fun setScreenFolds(folds: List<ScreenFold>) {
        uiLayoutProvider.updateFolds(folds)
    }

    fun setConnectedDisplays(displays: LayoutDisplayPair) {
        uiLayoutProvider.updateDisplays(displays)
    }

    fun onSettingsChanged() {
        val currentState = _emulatorState.value
        sessionCoroutineScope.launch {
            val sessionUpdateActions = emulatorSession.updateRetroAchievementsSettings(
                retroAchievementsRepository.isUserAuthenticated(),
                settingsRepository.isRetroAchievementsHardcoreEnabled(),
            )

            when (currentState) {
                is EmulatorState.RunningRom -> {
                    // Widescreen depends on hardcore mode, which a login can bring back.
                    applyGraphics(graphics.value)
                    emulatorManager.updateRomEmulatorConfiguration(currentState.rom, graphics.value)
                    drawWhilePaused(2)
                }
                is EmulatorState.RunningFirmware -> emulatorManager.updateFirmwareEmulatorConfiguration(currentState.console)
                else -> {
                    // Do nothing
                }
            }

            dispatchSessionUpdateActions(sessionUpdateActions)
        }
    }

    fun onCheatsChanged() {
        val rom = (_emulatorState.value as? EmulatorState.RunningRom)?.rom ?: return

        getRomInfo(rom)?.let {
            sessionCoroutineScope.launch {
                val cheats = getRomEnabledCheats(it)
                emulatorManager.updateCheats(cheats)
            }
        }
    }

    fun pauseEmulator(showPauseMenu: Boolean) {
        // Without the menu nobody would let a game go on that is still loading.
        if (showPauseMenu && !_emulatorState.value.isRunning()) return
        sessionCoroutineScope.launch {
            emulatorManager.pauseEmulator()
            if (showPauseMenu && _emulatorState.value.isRunning()) {
                _uiEvent.emit(EmulatorUiEvent.ShowPauseMenu)
            }
        }
    }

    fun resumeEmulator() {
        sessionCoroutineScope.launch {
            emulatorManager.resumeEmulator()
        }
    }

    fun resetEmulator() {
        if (_emulatorState.value.isRunning()) {
            sessionCoroutineScope.launch {
                emulatorManager.resetEmulator()
                _achievementsEvent.emit(RAEventUi.Reset)
            }
        }
    }

    fun exitEmulator(force: Boolean = false) {
        if (_emulatorState.value == EmulatorState.Stopping) return
        if (!force && retroAchievementsSubmissionHandler.hasPendingSubmissions()) {
            _uiEvent.tryEmit(EmulatorUiEvent.ShowPendingSubmissionsDialog)
            retroAchievementsSubmissionHandler.retrySubmissionsImmediately()
        } else {
            viewModelScope.launch {
                endGame()
                _uiEvent.tryEmit(EmulatorUiEvent.CloseEmulator)
            }
        }
    }

    private fun stopEmulatorAndExit() {
        _emulatorState.value = EmulatorState.Stopping
        emulatorManager.stopEmulator()
        _uiEvent.tryEmit(EmulatorUiEvent.CloseEmulator)
    }

    private fun startTrackingPlayTime(rom: Rom) {
        sessionCoroutineScope.launch {
            var lastTime = System.currentTimeMillis()
            while (isActive) {
                delay(1000)
                val now = System.currentTimeMillis()
                romsRepository.addRomPlayTime(rom, (now - lastTime).milliseconds)
                lastTime = now
            }
        }
    }

    // What hardcore mode and the settings allow right now.
    val canLoadStates get() = emulatorSession.areSaveStateLoadsAllowed()
    val canCheat get() = emulatorSession.areCheatsEnabled()
    val hasAchievements get() = emulatorSession.areRetroAchievementsEnabled()

    fun openAchievements() {
        _uiEvent.tryEmit(EmulatorUiEvent.ShowAchievementList)
    }

    private val runningRom get() = (_emulatorState.value as? EmulatorState.RunningRom)?.rom

    /** Lets a paused game show a change right away. Hardcore mode does not allow single frames. */
    private fun drawWhilePaused(frames: Int) {
        if (canLoadStates) emulatorManager.drawWhilePaused(frames)
    }

    fun onOpenRewind() {
        if (!_emulatorState.value.isRunning()) return
        if (!settingsRepository.isRewindEnabled()) {
            _toastEvent.tryEmit(ToastEvent.RewindNotEnabled)
            return
        }

        if (!emulatorSession.areSaveStateLoadsAllowed()) {
            _toastEvent.tryEmit(ToastEvent.RewindNotAvailableWhileRAHardcoreModeEnabled)
            return
        }

        sessionCoroutineScope.launch {
            emulatorManager.pauseEmulator()
            val rewindWindow = emulatorManager.getRewindWindow()
            if (rewindWindow.rewindStates.isEmpty()) {
                // The list would be nothing but a dark picture.
                _toastEvent.tryEmit(ToastEvent.NothingToRewind)
                emulatorManager.resumeEmulator()
            } else {
                _uiEvent.emit(EmulatorUiEvent.ShowRewindWindow(rewindWindow))
            }
        }
    }

    fun rewindToState(rewindSaveState: RewindSaveState) {
        sessionCoroutineScope.launch {
            emulatorManager.loadRewindState(rewindSaveState)
        }
    }

    /** For the menu, which keeps the game paused. Waits for the picture too, unless that needs the game to go on. */
    suspend fun saveStateToSlot(slot: SaveStateSlot): Boolean {
        val rom = runningRom ?: return false
        // The menu can close before this is done. The state still has to get its own picture then.
        return sessionCoroutineScope.async {
            // The name of a state whose file is gone.
            if (!slot.exists) saveStatesRepository.setRomSaveStateName(rom, slot, null)
            val picture = saveRomState(rom, slot)
            if (picture == null) _toastEvent.emit(ToastEvent.StateSaveFailed)
            if (canLoadStates) picture?.join()
            picture != null
        }.await()
    }

    fun loadStateFromSlot(slot: SaveStateSlot) {
        if (!slot.exists) {
            _toastEvent.tryEmit(ToastEvent.StateStateDoesNotExist)
        } else {
            sessionCoroutineScope.launch {
                (_emulatorState.value as? EmulatorState.RunningRom)?.let {
                    if (!loadRomState(it.rom, slot)) {
                        _toastEvent.emit(ToastEvent.StateLoadFailed)
                    }
                    emulatorManager.resumeEmulator()
                }
            }
        }
    }

    fun doQuickSave() {
        val currentState = _emulatorState.value
        when (currentState) {
            is EmulatorState.RunningRom -> {
                sessionCoroutineScope.launch {
                    emulatorManager.pauseEmulator()
                    val quickSlot = saveStatesRepository.getRomQuickSaveStateSlot(currentState.rom)
                    if (saveRomState(currentState.rom, quickSlot) != null) {
                        _toastEvent.emit(ToastEvent.QuickSaveSuccessful)
                    }
                    emulatorManager.resumeEmulator()
                }
            }
            is EmulatorState.RunningFirmware -> {
                _toastEvent.tryEmit(ToastEvent.CannotSaveStateWhenRunningFirmware)
            }
            else -> {
                // Do nothing
            }
        }
    }

    fun doQuickLoad() {
        val currentState = _emulatorState.value
        when (currentState) {
            is EmulatorState.RunningRom -> {
                if (emulatorSession.areSaveStateLoadsAllowed()) {
                    sessionCoroutineScope.launch {
                        emulatorManager.pauseEmulator()
                        val quickSlot = saveStatesRepository.getRomQuickSaveStateSlot(currentState.rom)
                        if (loadRomState(currentState.rom, quickSlot)) {
                            _toastEvent.emit(ToastEvent.QuickLoadSuccessful)
                        }
                        emulatorManager.resumeEmulator()
                    }
                } else {
                    _toastEvent.tryEmit(ToastEvent.CannotUseSaveStatesWhenRAHardcoreIsEnabled)
                }
            }
            is EmulatorState.RunningFirmware -> {
                _toastEvent.tryEmit(ToastEvent.CannotLoadStateWhenRunningFirmware)
            }
            else -> {
                // Do nothing
            }
        }
    }

    /** Null if the state could not be saved. Otherwise the job that stores its picture. */
    private suspend fun saveRomState(rom: Rom, slot: SaveStateSlot): Job? {
        val slotUri = try {
            saveStatesRepository.getRomSaveStateUri(rom, slot)
        } catch (_: SaveSlotLoadException) {
            return null
        }
        if (!emulatorManager.saveState(slotUri)) {
            return null
        }

        // The old picture would be wrong from now on, even if there will be no new one.
        saveStatesRepository.deleteRomSaveStateScreenshot(rom, slot)
        return sessionCoroutineScope.launch {
            takeScene?.invoke()?.let { withContext(Dispatchers.IO) { saveStatesRepository.setRomSaveStateScene(rom, slot, it) } }
            val picture = takePicture() ?: return@launch
            withContext(Dispatchers.IO) { saveStatesRepository.setRomSaveStateScreenshot(rom, slot, picture) }
        }
    }

    /** What the game shows, the touch screen below the top one. The picture comes from its next frame. */
    private suspend fun takePicture(): Bitmap? = coroutineScope {
        val capture = async { emulatorManager.takeScreenshot() }
        while (!capture.isCompleted) {
            drawWhilePaused(2)
            delay(30)
        }
        if (capture.await()) withContext(Dispatchers.Default) { screenshotFrameBufferProvider.getScreenshot() } else null
    }

    /** The touch screen of the paused game, or null if hardcore mode does not let it draw. */
    suspend fun takeTouchPicture(): Bitmap? = if (!canLoadStates) null else takePicture()?.let {
        Bitmap.createBitmap(it, 0, it.height / 2, it.width, it.height / 2)
    }

    private suspend fun loadRomState(rom: Rom, slot: SaveStateSlot): Boolean {
        if (!slot.exists) {
            return false
        }

        val slotUri = saveStatesRepository.getRomSaveStateUri(rom, slot)
        val success = emulatorManager.loadState(slotUri)
        if (success) {
            _achievementsEvent.emit(RAEventUi.Reset)
        }

        return success
    }

    private fun startObservingRuntimeInputLayoutConfiguration() {
        sessionCoroutineScope.launch {
            combine(
                _layout,
                _currentLayout,
                settingsRepository.getSoftInputBehaviour(),
                settingsRepository.isTouchHapticFeedbackEnabled(),
                settingsRepository.getSoftInputOpacity(),
            ) { layoutConfiguration, variant, softInputBehaviour, isHapticFeedbackEnabled, inputOpacity ->
                val layout = variant?.second
                if (layoutConfiguration == null || layout == null) {
                    null
                } else {
                    val opacity = if (layoutConfiguration.useCustomOpacity) {
                        layoutConfiguration.opacity
                    } else {
                        inputOpacity
                    }

                    RuntimeInputLayoutConfiguration(
                        softInputBehaviour = softInputBehaviour,
                        softInputOpacity = opacity,
                        isHapticFeedbackEnabled = isHapticFeedbackEnabled,
                        layoutOrientation = layoutConfiguration.orientation,
                        layout = layout,
                    )
                }
            }.collect(_runtimeLayout)
        }
    }

    private fun resetEmulatorState(newState: EmulatorState) {
        sessionCoroutineScope.notifyNewSessionStarted()
        emulatorSession.reset()
        raSessionJob = null
        _currentFps.value = null
        _emulatorState.value = newState
        _mainScreenBackground.value = RuntimeBackground.None
        _secondaryScreenBackground.value = RuntimeBackground.None
        _layout.value = null
    }

    private fun startObservingEmulatorEvents() {
        sessionCoroutineScope.launch {
            emulatorManager.emulatorEvents.collect {
                when (it) {
                    is EmulatorEvent.RumbleStart -> _rumbleEvent.tryEmit(RumbleEvent.RumbleStart(it.duration))
                    EmulatorEvent.RumbleStop -> _rumbleEvent.tryEmit(RumbleEvent.RumbleStop)
                    is EmulatorEvent.Stop -> {
                        when (it.reason) {
                            EmulatorEvent.Stop.Reason.GBAModeNotSupported -> _toastEvent.tryEmit(ToastEvent.GbaModeNotSupported)
                            EmulatorEvent.Stop.Reason.BadExceptionRegion -> _toastEvent.tryEmit(ToastEvent.InternalError)
                            // The game has switched the console off, so there is no place to go back to.
                            EmulatorEvent.Stop.Reason.PowerOff -> runningRom?.let(::forgetPlace)
                        }
                        // The user can have stopped it at the same moment. Then it closes anyway.
                        if (_emulatorState.value != EmulatorState.Stopping) stopEmulatorAndExit()
                    }
                }
            }
        }
    }

    private fun startObservingAchievementEvents() {
        sessionCoroutineScope.launch {
            emulatorManager.observeRetroAchievementEvents().collect {
                when (it) {
                    is RAEvent.OnAchievementPrimed -> onAchievementPrimed(it.achievementId)
                    is RAEvent.OnAchievementUnPrimed -> onAchievementUnPrimed(it.achievementId)
                    is RAEvent.OnAchievementTriggered -> onAchievementTriggered(it.achievementId)
                    is RAEvent.OnAchievementProgressUpdated -> onAchievementProgressUpdated(it)
                    is RAEvent.OnLeaderboardAttemptStarted -> onLeaderboardAttemptStarted(it)
                    is RAEvent.OnLeaderboardAttemptUpdated -> onLeaderboardAttemptUpdated(it)
                    is RAEvent.OnLeaderboardAttemptCompleted -> onLeaderboardAttemptCompleted(it)
                    is RAEvent.OnLeaderboardAttemptCancelled -> onLeaderboardAttemptCancelled(it)
                }
            }
        }
    }

    private fun startObservingMainScreenBackground() {
        sessionCoroutineScope.launch {
            combine(_currentLayout, ensureEmulatorIsRunning()) { variant, _ ->
                val layout = variant?.second
                if (layout == null) {
                    RuntimeBackground.None
                } else {
                    loadBackground(layout.mainScreenLayout.backgroundId, layout.mainScreenLayout.backgroundMode)
                }
            }.collect(_mainScreenBackground)
        }
    }

    private fun startObservingSecondaryScreenBackground() {
        sessionCoroutineScope.launch {
            combine(_currentLayout, ensureEmulatorIsRunning()) { variant, _ ->
                val layout = variant?.second
                if (layout == null) {
                    RuntimeBackground.None
                } else {
                    loadBackground(layout.secondaryScreenLayout.backgroundId, layout.secondaryScreenLayout.backgroundMode)
                }
            }.collect(_secondaryScreenBackground)
        }
    }

    private fun startObservingLayoutForRom(rom: Rom) {
        val romLayoutId = rom.config.layoutId
        val layoutFlow = if (romLayoutId == null) {
            getGlobalLayoutFlow()
        } else {
            // Load and observe ROM layout but switch to global layout if the ROM layout stops existing
            layoutsRepository.observeLayout(romLayoutId)
                .onCompletion {
                    emitAll(getGlobalLayoutFlow())
                }
        }

        sessionCoroutineScope.launch {
            combine(layoutFlow, ensureEmulatorIsRunning()) { layout, _ ->
                layout
            }.collect(_layout)
        }
    }

    private val graphics = MutableStateFlow(GraphicsChoice())
    val showingOriginal get() = graphics.value.original
    /** The name of the look that the letters of the game have now. */
    val letterLook get() = Field.letters.describe(graphics.value.letters)
    private var wideView: WideView? = null
    private var wideWorld = false

    /**
     * What widescreen is doing right now, or null if it is off. [sidesVisible] tells if a panel has room for a wide view.
     * [needed] is the screen that has this room if only one of them has it, so that R3 can bring the picture there.
     */
    fun widescreenStatus(sidesVisible: Boolean, needed: String?): String? {
        if (graphics.value.wideWorld) {
            if (!wideWorld) return "Widescreen is off in hardcore mode"
            return when (MelonEmulator.getWideWorldState()) {
                3 -> when {
                    sidesVisible -> "Wide 3D"
                    needed != null -> "Wide 3D needs the $needed screen. R3 swaps the pictures"
                    else -> "Wide 3D has no room beside the picture"
                }
                1 -> "Wide 3D needs OpenGL"
                else -> "Wide 3D is ready. This scene is 4:3"
            }
        }
        val wanted = graphics.value.wideView ?: return null
        if (wideView == null) return "Widescreen is off in hardcore mode"
        return when (MelonEmulator.getWidescreenState()) {
            3 -> "Widescreen ${if (wanted.shape > 1.3f) "16:9" else "16:10"}"
            2 -> "Widescreen is ready. This scene is 4:3"
            else -> "Widescreen is waiting for the game"
        }
    }

    /** The wanted pack, with the store revision so a reinstalled pack loads again. */
    private val packRequest = MutableStateFlow<Pair<PackRef, Int>?>(null)
    private var activePack: ActivePack? = null
    val packName get() = activePack?.name
    val packCounts get() = activePack?.counts()

    fun setGraphics(choice: GraphicsChoice) {
        // A pack stays loaded behind Original, which makes switching back quick.
        val request = choice.pack?.let { it to packs.revision }
        applyGraphics(choice.copy(packReady = activePack != null && request == packRequest.value))
        packRequest.value = request
    }

    private fun applyGraphics(choice: GraphicsChoice) {
        val rom = runningRom ?: return
        val old = graphics.value
        if (old.wide != choice.wide) MelonEmulator.setHorizonWide(choice.wide)
        // Changing the game's memory is not allowed in hardcore mode, like cheats.
        val view = choice.wideView.takeIf { emulatorSession.areCheatsEnabled() }
        val otherView = old.wide != choice.wide || view !== wideView
        if (view !== wideView) MelonEmulator.setWidescreen(view?.numbers ?: IntArray(0), view?.shape ?: 1f)
        wideView = view
        // The game can notice this too, because it learns that objects beside the picture are visible.
        val world = choice.wideWorld && emulatorSession.areCheatsEnabled()
        if (world != wideWorld) MelonEmulator.setWideWorld(world)
        wideWorld = world
        val otherTextures = old.textures != choice.textures
        if (otherTextures) MelonEmulator.setTextures(choice.textures)
        val otherLetters = old.letters != choice.letters
        if (otherLetters) MelonEmulator.setLetters(choice.letters)
        val otherLight = old.shadows != choice.shadows || old.rim != choice.rim || old.sun != choice.sun
        if (old.shadows != choice.shadows) MelonEmulator.setShadows(choice.shadows)
        if (old.rim != choice.rim) MelonEmulator.setRimLight(choice.rim)
        if (old.sun != choice.sun) MelonEmulator.setSunShadows(choice.sun)
        graphics.value = choice
        // Final filters use the presentation shader only. Native settings are applied
        // by the emulator thread on the next frame when the 3D choice changes.
        val otherRenderer = old.scale != choice.scale || old.original != choice.original ||
            old.packReady != choice.packReady || old.wideWorld != choice.wideWorld || (old.textures > 0) != (choice.textures > 0) || otherLetters ||
            (old.shadows > 0) != (choice.shadows > 0) || (old.rim > 0) != (choice.rim > 0) || (old.sun > 0) != (choice.sun > 0)
        if (otherRenderer || otherView || otherTextures || otherLight) sessionCoroutineScope.launch {
            if (otherRenderer) emulatorManager.updateRomEmulatorConfiguration(rom, graphics.value)
            // The game needs a few frames until it uses the numbers of another view.
            drawWhilePaused(6)
            finishWhilePaused()
        }
    }

    /** Better textures and letters are made beside the game, so a paused one shows them a little later. */
    private suspend fun finishWhilePaused() {
        repeat(12) {
            delay(150)
            if (graphics.value.textures == 0 && graphics.value.letters == 0) return
            val finished = MelonEmulator.getMissingTextures() == 0 && !MelonEmulator.hasUnfinishedLetters()
            // The DS shows a 3D picture one frame after it was drawn, so the finished one needs these frames too.
            drawWhilePaused(2)
            if (finished) return
        }
    }

    private fun startLoadingPacks() {
        packRequest.value = null
        sessionCoroutineScope.launch {
            packRequest.collectLatest { request ->
                val ref = request?.first ?: return@collectLatest
                val installed = withContext(Dispatchers.IO) { packs.find(ref) }
                if (installed == null) {
                    _toastEvent.tryEmit(ToastEvent.PackNotInstalled)
                    return@collectLatest
                }
                val pack = ActivePack(installed)
                try {
                    withContext(Dispatchers.IO) { pack.loadFonts() }
                    pack.use()
                    activePack = pack
                    applyGraphics(graphics.value.copy(packReady = true))
                    // The images are read when the game first needs them, so a paused game shows them a little later.
                    repeat(4) {
                        delay(400)
                        drawWhilePaused(2)
                    }
                    // Another choice or the end of the game cancels this.
                    awaitCancellation()
                } finally {
                    activePack = null
                    pack.close()
                }
            }
        }
    }

    private fun startObservingRendererConfiguration() {
        graphics.value = GraphicsChoice()
        wideView = null
        wideWorld = false
        startLoadingPacks()
        sessionCoroutineScope.launch {
            combine(settingsRepository.observeRenderConfiguration(), graphics) { base, choice ->
                val native = choice.renderer(base)
                RuntimeRendererConfiguration(
                    choice.filter(false, base.videoFiltering),
                    native.resolutionScaling,
                    choice.filter(true, base.videoFiltering),
                    native.renderer == me.magnum.melonds.domain.model.VideoRenderer.OPENGL,
                    choice.wide,
                )
            }.collect(_runtimeRendererConfiguration)
        }
    }

    private fun startObservingLayoutForFirmware() {
        _layout.value = null

        sessionCoroutineScope.launch {
            combine(getGlobalLayoutFlow(), ensureEmulatorIsRunning()) { layout, _ ->
                layout
            }.collect(_layout)
        }
    }

    private suspend fun loadBackground(backgroundId: UUID?, mode: BackgroundMode): RuntimeBackground {
        return if (backgroundId == null) {
            RuntimeBackground(null, mode)
        } else {
            val background = backgroundsRepository.getBackground(backgroundId)
            RuntimeBackground(background, mode)
        }
    }

    private fun getGlobalLayoutFlow(): Flow<LayoutConfiguration> {
        return settingsRepository.observeSelectedLayoutId()
            .flatMapLatest {
                layoutsRepository.observeLayout(it)
                    .onCompletion {
                        emitAll(layoutsRepository.observeLayout(LayoutConfiguration.DEFAULT_ID))
                    }
            }
    }

    private fun getRomInfo(rom: Rom): RomInfo? {
        val fileRomProcessor = romFileProcessorFactory.getFileRomProcessorForDocument(rom.uri)
        return fileRomProcessor?.getRomInfo(rom)
    }

    fun isSustainedPerformanceModeEnabled(): Boolean {
        return settingsRepository.isSustainedPerformanceModeEnabled()
    }

    fun getFpsCounterPosition(): FpsCounterPosition {
        return settingsRepository.getFpsCounterPosition()
    }

    private suspend fun getRomEnabledCheats(romInfo: RomInfo): List<Cheat> {
        if (!settingsRepository.areCheatsEnabled() || !emulatorSession.areCheatsEnabled()) {
            return emptyList()
        }

        return cheatsRepository.getRomEnabledCheats(romInfo)
    }

    private suspend fun getRomAchievementData(rom: Rom): GameAchievementData {
        if (!retroAchievementsRepository.isUserAuthenticated()) {
            return GameAchievementData.withDisabledRetroAchievementsIntegration(GameAchievementData.IntegrationStatus.DISABLED_NOT_LOGGED_IN)
        }

        return retroAchievementsRepository.getUserGameData(rom.retroAchievementsHash, emulatorSession.isRetroAchievementsHardcoreModeEnabled).fold(
            onSuccess = { userGameData ->
                val gameSummary = retroAchievementsRepository.getGameSummary(rom.retroAchievementsHash)

                if (userGameData != null) {
                    val achievements = userGameData.sets.flatMap { it.achievements }
                    val leaderboards = userGameData.sets.flatMap { it.leaderboards }
                    val hasLeaderboards = leaderboards.isNotEmpty() && emulatorSession.areLeaderboardsEnabled()

                    if (achievements.isEmpty() && !hasLeaderboards) {
                        GameAchievementData.withLimitedRetroAchievementsIntegration(
                            richPresencePatch = gameSummary?.richPresencePatch,
                            icon = gameSummary?.icon,
                        )
                    } else {
                        val lockedAchievements = achievements.filter { !it.isUnlocked }.map { RASimpleAchievement(it.achievement.id, it.achievement.memoryAddress) }
                        val leaderboards = if (hasLeaderboards) {
                            leaderboards.map { RASimpleLeaderboard(it.id, it.mem, it.format) }
                        } else {
                            emptyList()
                        }

                        GameAchievementData.withFullRetroAchievementsIntegration(
                            lockedAchievements = lockedAchievements,
                            leaderboards = leaderboards,
                            totalAchievementCount = achievements.size,
                            richPresencePatch = gameSummary?.richPresencePatch,
                            icon = gameSummary?.icon,
                        )
                    }
                } else {
                    GameAchievementData.withDisabledRetroAchievementsIntegration(
                        status = GameAchievementData.IntegrationStatus.DISABLED_GAME_NOT_FOUND,
                        icon = gameSummary?.icon,
                    )
                }
            },
            onFailure = {
                // Maybe we have the game summary cached. Could allow the icon to be displayed, which looks better
                val gameSummary = retroAchievementsRepository.getGameSummary(rom.retroAchievementsHash)
                GameAchievementData.withDisabledRetroAchievementsIntegration(GameAchievementData.IntegrationStatus.DISABLED_LOAD_ERROR, gameSummary?.icon)
            }
        )
    }

    private fun onAchievementTriggered(achievementId: Long) {
        sessionCoroutineScope.launch {
            retroAchievementsRepository.getAchievement(achievementId).onSuccess { achievement ->
                if (achievement != null) {
                    val isHardcoreModeEnabled = emulatorSession.isRetroAchievementsHardcoreModeEnabled
                    retroAchievementsSubmissionHandler.addPendingAchievementSubmission(achievement, isHardcoreModeEnabled)
                }
            }
        }
    }

    private fun onAchievementPrimed(achievementId: Long) {
        if (settingsRepository.areRetroAchievementsActiveChallengeIndicatorsEnabled()) {
            sessionCoroutineScope.launch {
                retroAchievementsRepository.getAchievement(achievementId).onSuccess { achievement ->
                    if (achievement != null) {
                        _achievementsEvent.emit(RAEventUi.AchievementPrimed(achievement))
                    }
                }
            }
        }
    }

    private fun onAchievementUnPrimed(achievementId: Long) {
        sessionCoroutineScope.launch {
            retroAchievementsRepository.getAchievement(achievementId).onSuccess { achievement ->
                if (achievement != null) {
                    _achievementsEvent.emit(RAEventUi.AchievementUnPrimed(achievement))
                }
            }
        }
    }

    private fun onAchievementProgressUpdated(progressEvent: RAEvent.OnAchievementProgressUpdated) {
        if (settingsRepository.areRetroAchievementsProgressIndicatorsEnabled()) {
            sessionCoroutineScope.launch {
                retroAchievementsRepository.getAchievement(progressEvent.achievementId).onSuccess { achievement ->
                    if (achievement != null) {
                        _achievementsEvent.emit(RAEventUi.AchievementProgressUpdated(achievement, progressEvent.current, progressEvent.target, progressEvent.progress))
                    }
                }
            }
        }
    }

    private fun onLeaderboardAttemptStarted(startEvent: RAEvent.OnLeaderboardAttemptStarted) {
        sessionCoroutineScope.launch {
            if (settingsRepository.areRetroAchievementsLeaderboardIndicatorsEnabled()) {
                val leaderboard = retroAchievementsRepository.getLeaderboard(startEvent.leaderboardId)
                if (leaderboard != null) {
                    val setSummary = retroAchievementsRepository.getAchievementSetSummary(leaderboard.setId)
                    if (setSummary != null) {
                        _achievementsEvent.emit(RAEventUi.LeaderboardAttemptStarted(leaderboard, setSummary.iconUrl))
                    }
                }
            }
        }
    }

    private fun onLeaderboardAttemptUpdated(updateEvent: RAEvent.OnLeaderboardAttemptUpdated) {
        sessionCoroutineScope.launch {
            if (settingsRepository.areRetroAchievementsLeaderboardIndicatorsEnabled()) {
                _achievementsEvent.emit(RAEventUi.LeaderboardAttemptUpdated(updateEvent.leaderboardId, updateEvent.formattedValue))
            }
        }
    }

    private fun onLeaderboardAttemptCompleted(completionEvent: RAEvent.OnLeaderboardAttemptCompleted) {
        sessionCoroutineScope.launch {
            retroAchievementsRepository.getLeaderboard(completionEvent.leaderboardId)?.let { leaderboard ->
                retroAchievementsSubmissionHandler.addPendingLeaderboardSubmission(leaderboard, completionEvent.value, completionEvent.formattedValue)
            }
        }
    }

    private fun onLeaderboardAttemptCancelled(cancelEvent: RAEvent.OnLeaderboardAttemptCancelled) {
        sessionCoroutineScope.launch {
            _achievementsEvent.emit(RAEventUi.LeaderboardAttemptCancelled(cancelEvent.leaderboardId))
        }
    }

    private fun startRetroAchievementsSession(rom: Rom) {
        sessionCoroutineScope.launch {
            val achievementData = getRomAchievementData(rom)
            emulatorSession.updateRetroAchievementsIntegrationStatus(achievementData.retroAchievementsIntegrationStatus)
            if (!achievementData.isRetroAchievementsIntegrationEnabled) {
                if (achievementData.retroAchievementsIntegrationStatus == GameAchievementData.IntegrationStatus.DISABLED_LOAD_ERROR) {
                    _raIntegrationEvent.tryEmit(RAIntegrationEvent.Failed(achievementData.icon))
                }

                return@launch
            }

            raSessionJob = launch {
                // Wait until the emulator has actually started
                ensureEmulatorIsRunning().firstOrNull()

                val isHardcoreModeEnabled = emulatorSession.isRetroAchievementsHardcoreModeEnabled
                val startResult = retroAchievementsRepository.startSession(rom.retroAchievementsHash, isHardcoreModeEnabled)
                if (startResult.isFailure) {
                    _raIntegrationEvent.tryEmit(RAIntegrationEvent.Failed(achievementData.icon))
                } else {
                    launch {
                        retroAchievementsSubmissionHandler.startEmulatorSession().collect(_achievementsEvent)
                    }

                    emulatorManager.setupRetroAchievements(achievementData)
                    if (achievementData.hasAchievements) {
                        _raIntegrationEvent.tryEmit(
                            RAIntegrationEvent.Loaded(
                                icon = achievementData.icon,
                                unlockedAchievements = achievementData.unlockedAchievementCount,
                                totalAchievements = achievementData.totalAchievementCount,
                            )
                        )
                    } else {
                        _raIntegrationEvent.tryEmit(RAIntegrationEvent.LoadedNoAchievements(achievementData.icon))
                    }

                    delay(30.seconds)
                    while (isActive) {
                        // TODO: Should we pause the session if the app goes to background? If so, how?
                        val richPresenceDescription = MelonEmulator.getRichPresenceStatus()
                        retroAchievementsRepository.sendSessionHeartbeat(rom.retroAchievementsHash, isHardcoreModeEnabled, richPresenceDescription)
                        delay(2.minutes)
                    }
                }
            }
        }
    }

    private fun startTrackingFps() {
        sessionCoroutineScope.launch {
            while (isActive) {
                delay(1.seconds)
                _currentFps.value = emulatorManager.getFps().roundToInt()
            }
        }
    }

    private fun ensureEmulatorIsRunning(): Flow<Unit> {
        return _emulatorState.filter { it.isRunning() }.take(1).map { }
    }

    private suspend fun startEmulatorSession(sessionType: EmulatorSession.SessionType) {
        val isUserAuthenticatedInRetroAchievements = retroAchievementsRepository.isUserAuthenticated()
        val isRetroAchievementsHardcoreModeEnabled = settingsRepository.isRetroAchievementsHardcoreEnabled()
        emulatorSession.startSession(
            areRetroAchievementsEnabled = isUserAuthenticatedInRetroAchievements,
            isRetroAchievementsHardcoreModeEnabled = isRetroAchievementsHardcoreModeEnabled,
            sessionType = sessionType,
        )
    }

    private fun dispatchSessionUpdateActions(actions: List<EmulatorSessionUpdateAction>) {
        actions.forEach {
            when (it) {
                EmulatorSessionUpdateAction.DisableRetroAchievements -> {
                    _achievementsEvent.tryEmit(RAEventUi.Reset)
                    emulatorManager.unloadRetroAchievementsData()
                    raSessionJob?.cancel()
                    raSessionJob = null
                }
                EmulatorSessionUpdateAction.EnableRetroAchievements -> {
                    (emulatorSession.currentSessionType() as? EmulatorSession.SessionType.RomSession)?.rom?.let { currentRom ->
                        startRetroAchievementsSession(currentRom)
                    }
                }
                EmulatorSessionUpdateAction.NotifyRetroAchievementsModeSwitch -> {
                    _toastEvent.tryEmit(ToastEvent.CannotSwitchRetroAchievementsMode)
                }
            }
        }
    }

    override fun onCleared() {
        super.onCleared()
        sessionCoroutineScope.cancel()
        // Android can also close an activity whose game has only been paused.
        runBlocking { withTimeoutOrNull(5.seconds) { savingGame?.join() } }
        emulatorManager.stopEmulator()
        emulatorManager.cleanEmulator()
        if (launched === this) launched = null
    }

    private class EmulatorSessionCoroutineScope : CoroutineScope {
        private var currentCoroutineContext: CoroutineContext = EmptyCoroutineContext

        override val coroutineContext: CoroutineContext get() = currentCoroutineContext

        fun notifyNewSessionStarted() {
            cancel()
            currentCoroutineContext = SupervisorJob() + Dispatchers.Main.immediate
        }

        fun cancel() {
            currentCoroutineContext.cancel()
        }
    }
}