package me.magnum.melonds.ui.emulator

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch

/**
 * Android ends an app a tenth of a second after somebody has swiped it away, unless one of its receivers is at work.
 * This one is at work until the place in the game is saved.
 */
class PlaceReceiver : BroadcastReceiver() {

    companion object {
        fun keepAppAlive(context: Context) {
            context.sendBroadcast(Intent(context, PlaceReceiver::class.java).addFlags(Intent.FLAG_RECEIVER_FOREGROUND))
        }
    }

    override fun onReceive(context: Context, intent: Intent) {
        val work = goAsync()
        CoroutineScope(Dispatchers.Default).launch {
            EmulatorViewModel.waitForPlace()
            work.finish()
        }
    }
}
