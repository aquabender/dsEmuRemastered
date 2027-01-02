package me.magnum.melonds.domain.model

import android.net.Uri
import java.util.*

data class SaveStateSlot(
    val slot: Int,
    val exists: Boolean,
    val lastUsedDate: Date?,
    val screenshot: Uri?,
    /** What the player calls this state. */
    val name: String? = null,
) {
    /** The app gives the other two a name. */
    val canHaveName get() = slot != QUICK_SAVE_SLOT && slot != LEFT_OFF_SLOT

    companion object {
        const val QUICK_SAVE_SLOT = 0

        /** Where the game was left the last time. The app fills this one by itself. */
        const val LEFT_OFF_SLOT = 9
    }
}