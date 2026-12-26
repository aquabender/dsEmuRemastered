package me.magnum.melonds.domain.model

import android.net.Uri
import java.util.*

data class SaveStateSlot(val slot: Int, val exists: Boolean, val lastUsedDate: Date?, val screenshot: Uri?) {

    companion object {
        const val QUICK_SAVE_SLOT = 0

        /** Where the game was left the last time. The app fills this one by itself. */
        const val LEFT_OFF_SLOT = 9
    }
}