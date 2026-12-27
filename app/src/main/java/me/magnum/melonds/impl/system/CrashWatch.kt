package me.magnum.melonds.impl.system

import android.app.ActivityManager
import android.app.ApplicationExitInfo
import android.content.Context
import android.os.Build
import android.os.Process
import android.system.OsConstants
import androidx.core.content.edit
import androidx.core.content.getSystemService
import dagger.hilt.android.qualifiers.ApplicationContext
import me.magnum.melonds.domain.model.rom.Rom
import javax.inject.Inject
import javax.inject.Singleton

/**
 * Remembers which game is about to go on where it was left, until it runs. If the app crashes in between, the state can
 * be the reason. Without this, it would crash at every start of the game.
 */
@Singleton
class CrashWatch @Inject constructor(@ApplicationContext private val context: Context) {
    private val notes = context.getSharedPreferences("crash_watch", Context.MODE_PRIVATE)

    /** [rom] goes on now. The note has to be on the disk before that. */
    fun begin(rom: Rom) = notes.edit(commit = true) {
        putString("rom", rom.uri.toString())
        putInt("process", Process.myPid())
    }

    fun end() = notes.edit(commit = true) { clear() }

    /**
     * Whether the app crashed the last time when [rom] went on. It is no crash if Android or the user ended the app.
     * Before Android 11 there is no way to tell, so that counts as a crash too.
     */
    fun hasCrashed(rom: Rom): Boolean {
        if (notes.getString("rom", null) != rom.uri.toString()) return false
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) return true
        val exit = context.getSystemService<ActivityManager>()
            ?.getHistoricalProcessExitReasons(null, notes.getInt("process", 0), 1)?.firstOrNull()
        return when (exit?.reason) {
            ApplicationExitInfo.REASON_CRASH,
            ApplicationExitInfo.REASON_CRASH_NATIVE,
            ApplicationExitInfo.REASON_ANR,
            ApplicationExitInfo.REASON_INITIALIZATION_FAILURE -> true
            ApplicationExitInfo.REASON_SIGNALED -> exit.status != OsConstants.SIGKILL
            else -> false
        }
    }
}
