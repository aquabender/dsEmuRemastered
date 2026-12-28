package me.magnum.melonds.ui.menu

import androidx.activity.result.ActivityResultCaller
import androidx.activity.result.contract.ActivityResultContracts

/** The other screens that a page can open. [tell] passes on what comes back from them, to the menu that is open then. */
internal open class MenuResults<M : GameMenu>(caller: ActivityResultCaller, tell: (M.() -> Unit) -> Unit) {
    val settings = caller.registerForActivityResult(ActivityResultContracts.StartActivityForResult()) { tell { onSettings() } }
    val cheats = caller.registerForActivityResult(ActivityResultContracts.StartActivityForResult()) { tell { onCheats() } }
    val pack = caller.registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) tell { importPack(uri) }
    }
    val profile = caller.registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) tell { importProfile(uri) }
    }
    val profileCopy = caller.registerForActivityResult(ActivityResultContracts.CreateDocument("application/json")) { uri ->
        if (uri != null) tell { exportProfile(uri) }
    }
}
