package me.magnum.melonds.ui.romdetails.ui

import android.net.Uri
import android.view.KeyEvent
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.material.MaterialTheme
import androidx.compose.material.Scaffold
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.input.key.Key
import androidx.compose.ui.input.key.key
import androidx.compose.ui.input.key.onPreviewKeyEvent
import com.google.accompanist.systemuicontroller.rememberSystemUiController
import me.magnum.melonds.domain.model.rom.Rom
import me.magnum.melonds.domain.model.rom.config.RomConfig
import me.magnum.melonds.ui.common.MelonPreviewSet
import me.magnum.melonds.ui.romdetails.model.RomRetroAchievementsUiState
import me.magnum.melonds.ui.theme.MelonTheme
import me.magnum.rcheevosapi.model.RAAchievement
import java.util.Date

@Composable
fun RomDetailsScreen(
    rom: Rom,
    retroAchievementsUiState: RomRetroAchievementsUiState,
    onNavigateBack: () -> Unit,
    onLaunchRom: (Rom) -> Unit,
    onRetroAchievementsLogin: (username: String, password: String) -> Unit,
    onRetroAchievementsRetryLoad: () -> Unit,
    onViewAchievement: (RAAchievement) -> Unit,
) {
    val systemUiController = rememberSystemUiController()
    val focusRequester = remember { FocusRequester() }

    systemUiController.isNavigationBarContrastEnforced = false

    Scaffold(
        modifier = Modifier.onPreviewKeyEvent {
            if (it.nativeKeyEvent.action == KeyEvent.ACTION_DOWN && it.key == Key.ButtonStart) {
                onLaunchRom(rom)
            }
            false
        },
        topBar = {
            RomHeaderUi(
                modifier = Modifier.fillMaxWidth(),
                rom = rom,
                initialFocusRequester = focusRequester,
                onLaunchRom = { onLaunchRom(rom) },
                onNavigateBack = onNavigateBack,
            )
        },
        backgroundColor = MaterialTheme.colors.surface,
        contentWindowInsets = WindowInsets.safeDrawing,
    ) { padding ->
        RomRetroAchievementsUi(
            modifier = Modifier.fillMaxSize(),
            contentPadding = padding,
            retroAchievementsUiState = retroAchievementsUiState,
            onLogin = onRetroAchievementsLogin,
            onRetryLoad = onRetroAchievementsRetryLoad,
            onViewAchievement = onViewAchievement,
        )

        LaunchedEffect(focusRequester) {
            focusRequester.requestFocus()
        }
    }
}

@MelonPreviewSet
@Composable
private fun PreviewRomScreen() {
    MelonTheme {
        RomDetailsScreen(
            rom = Rom(
                name = "Professor Layton and the Unwound Future",
                developerName = "Nontendo",
                fileName = "layton.nds",
                uri = Uri.EMPTY,
                parentTreeUri = Uri.EMPTY,
                config = RomConfig(),
                lastPlayed = Date(),
                isDsiWareTitle = false,
                retroAchievementsHash = "",
            ),
            retroAchievementsUiState = RomRetroAchievementsUiState.LoggedOut,
            onNavigateBack = { },
            onLaunchRom = { },
            onRetroAchievementsLogin = { _, _ -> },
            onRetroAchievementsRetryLoad = { },
            onViewAchievement = { },
        )
    }
}