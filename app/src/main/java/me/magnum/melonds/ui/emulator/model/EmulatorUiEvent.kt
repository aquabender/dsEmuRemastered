package me.magnum.melonds.ui.emulator.model

import me.magnum.melonds.ui.emulator.rewind.model.RewindWindow

sealed class EmulatorUiEvent {
    data object ShowPauseMenu : EmulatorUiEvent()
    data class ShowRewindWindow(val rewindWindow: RewindWindow) : EmulatorUiEvent()
    data object ShowAchievementList : EmulatorUiEvent()
    data object ShowPendingSubmissionsDialog : EmulatorUiEvent()
    data object CloseEmulator : EmulatorUiEvent()
}