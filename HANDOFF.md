# Twinleaf DS · Milestone 6, part 4, update 1

## 1. What changed and why

On 2026-12-28 the owner tried the published part 4 on their Thor: "trying to swap back to both panels after selecting one crashes the game, when touching the small screen on one large, it focuses the big screen and moves my character, i dont know if this is intended. if it is keep it as it is but fix the crash please".

- **The crash is gone.** The owner wrote on 2026-12-29: "this was the last crash, its good now though". They also sent what **System → Last crash** says about the end of part 4, and that shows [the cause](docs/TESTS.md#the-cause): the app hung. The thread that draws was waiting for the next picture of a game that the menu had paused, with a time limit from Android that practically never came. To add the second panel, the main thread waited for a lock that this thread held.
- Two faults at this place are fixed:
  - The thread that draws kept the window of the second panel after Android had taken it away. Now it leaves the window first.
  - Whoever switched the panels waited for that thread without a limit, and Android ends an app that does not answer. This is what ended the app on the Thor. Now the switch goes on after two seconds at the latest.
- **An error while drawing on a panel no longer ends the app.** It tries that panel again.
- **System → Last crash** and **Last problem** are new. The first one shows when, why and where the app ended, also for a crash of the build before. The second one shows the last error with a panel that the app got over. The text can be shared, and the app sends nothing by itself.
- The pad stays on its row when a choice adds or removes rows above it, and the note about Wide 3D in the Display tab is right after a change of the panels.
- **The touch is intended and stays as it is.** The top screen of a DS cannot feel a touch, so a finger on its small picture reaches the touch screen below it.

[Milestone 6](docs/MILESTONE-6.md#back-to-both-panels) says how it works. The owner approved the build, and it was published on 2026-12-29 as [twinleaf-m6-part-4-update-1-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-4-update-1-debug), the newest release.

## 2. Files

The app code is at f560f808 on `thor-dual-screen`. Later commits only change tests and documents. Changed since the published part 4, which is built from 870f45bd. Paths are below `app/src/main/java/me/magnum/melonds/` unless they say otherwise:

- **Kotlin, the windows of the panels:** `ui/emulator/EmulatorSurfaceView.kt` (rewritten), `ui/emulator/render/GlContext.kt`, `FrameRenderCoordinator.kt`, `ExternalPresentation.kt`, `ui/emulator/EmulatorActivity.kt` (`updateDisplays`), `ThorIdentification.kt`.
- **Kotlin, the last crash and the last problem:** `impl/system/CrashReport.kt` (new), `MelonDSApplication.kt`, `ui/menu/GameMenu.kt` (`system`).
- **Kotlin, the menu:** `ui/menu/MenuCursor.kt` (`fit`), `PageBuilder.kt` (`choice`, `words`), `TabbedMenu.kt`, `GameMenu.kt` (`widescreen`).
- **C/C++, JNI, Gradle, CMake, resources and assets:** no change.
- **Tests and tools:** `app/src/androidTest/java/me/magnum/melonds/EmulatorSurfaceViewTest.kt` (new), `app/src/test/java/me/magnum/melonds/CrashReportTest.kt` (new), `MenuTest.kt`, `tools/menu/one_panel_test.py` (parts `switch`, `stuck` and `endless`, the last one added after the release), `tools/menu/menu_test.py` (part `crash`, and `in_front`, which `library_test.py` and `tools/states/resume_test.py` use too). These three also have small corrections, see the test report.

## 3. Build status

Passing for arm64-v8a, armeabi-v7a and x86_64. APK SHA-256 `1820351089f4eef300f142d05f3646af7f5843738c4e8526fe87a89b8e923430`, same signer as before, versionCode 40, built from f560f808. The local package is `../Milestone-6-part-4-update-1/`. The files of the release were read back from the public links, and their hashes match.

Everything passes on this build: 77 JVM tests, 21 instrumentation tests, 133 checks of `one_panel_test.py`, 92 of `library_test.py`, 53 of `menu_test.py`, 19 of `scene_test.py` and 70 of `resume_test.py`, the last ones both with the states in the app's own folder and beside the games. 15 views of the test scenes are identical to part 4 with one and with two panels, pixel by pixel, except for a dot that moves.

The native libraries and the assets are byte-identical to part 4. The [test report](docs/TESTS.md#milestone-6-part-4-update-1--from-one-panel-back-to-both) has the details.

## 4. Known bugs and open points

- **The wait behind the crash is still possible, and in one case it still ends the app.** Android can name a time limit for the next picture that never comes, and the app passes it on as it is: `ChoreographerVSyncFrameRenderer.onVsync`, `FrameRenderCoordinator.renderFrame`, `presentFrame` in `MelonDSAndroidJNI.cpp`, `FrameQueue::getPresentFrame`. While the menu pauses the game, the thread that draws then stands still until the game goes on. The picture behind the menu does not move, and going from both panels to one takes two seconds. If no place is saved, **Stop** frees the emulator while the thread waits in it. Then `onDestroy` hangs, and the app crashes with `pthread_mutex_lock called on a destroyed mutex`. That is so with **Continue where you left off** switched off, and by the code also in hardcore mode and in DSi mode. The owner has been asked about a fix on 2026-12-29.
- The owner did not go through the checks of part 4 and of its update one by one, and there is no report about the patches of Milestone 4. Which of two weak points led to the message "could not continue" on the Thor cannot be told. A place that an older build has cut off stays damaged, so the message can come up one more time.
- **One weak point in the core:** the drawing thread waits for the next picture inside the emulator instance (`presentFrame` in `MelonDSAndroidJNI.cpp`), and `stopEmulation` frees that instance without waiting for the thread. It comes with upstream. If the wait has no end, that is the crash above. With normal waits it was never seen to fail: in 100 stops here, 40 of them with a longer wait than normal, nothing happened, because freeing the console takes longer than the wait. A lock around both would rule it out.
- **One panel:** a small 3D screen in the corner has no wide sides, and the menu says so. Side by side with a turn of 90° or 270° is small on a wide panel. A device that never had a second display keeps the layout editor of melonDS and only gets the menu beside the game. The menu beside the game does not look for a cutout of the display on the side of the picture.
- With two panels, Reset and Stop are below up to three rows of cards in the Games tab after many games. Beside the game on one panel they are right below the running game. The same order could be used for two panels.
- `res/drawable-xhdpi/logo_splash.png` from upstream is not used any more.
- **The numbers for trees and bushes fit only the USA version of Phantom Hourglass.** The way works for any game, but every version of a game needs its own line in `wide3d.txt`, found with a copy of that game. The European and the Japanese version are not covered.
- In Phantom Hourglass the sides are confirmed on the Thor on land. The Temple of the Ocean King, the sea and everything later are open, also for the new limits. The sea is drawn by another part of the game (around 021014FC), and nobody has looked for its limits. For Animal Crossing the owner had a list of checks and reported no fault. No other commercial game has been run.
- In Phantom Hourglass a closing circle can be cut straight at the old border by up to six pixels for one game frame. In Animal Crossing the circle is only known from its arcs on the LCD, so its edge can look a little straight while it just touches the left and right border. A game that draws the black around its circle as a plain 2D layer would keep bright sides until the circle has left the borders. Neither of the two games does that.
- A game that leaves out what lies beside the LCD has gaps there, or things appear late, like single small trees at the horizon in Animal Crossing. The app cannot see that from the outside, and only games in `wide3d.txt` get more.
- In the dream at the end of the first film of Phantom Hourglass, a thin stripe of sky stands at the far left and right. The tunnel of the game ends there.
- 3D surfaces that cross the old border are shaded slightly differently in the middle, because they are now cut further out.
- A sky made of several flat pieces does not go on at the sides. A game that only shows a stored copy of its 3D picture stays 4:3. A game that draws two halves of one scene in alternate frames could flicker at the sides. No test covers that.
- The hardware's box test also uses the wider cut, so a game that asks it can send more than on a DS. Its polygon and corner counters include the sides.
- Going on is off in hardcore mode and in DSi mode. A state from a version of the core with another format is not used, and then the game starts from the beginning.
- When a game ends, a receiver keeps the app alive until the state is in its folder, but for five seconds at most. A state that is not there by then stays in the app's own storage (`no_backup/left_off`) and is used from there. Uninstalling the app deletes it.
- Before Android 11 the system does not say how an app ended. There the app also asks after it was only closed within three seconds after going on.
- After going on where a game was left, a half-finished counter inside an achievement starts again. The state is loaded before the achievements are.
- RetroAchievements works in casual mode, also with widescreen. That was [tried with a stand-in for the server](docs/TESTS.md#retroachievements). Two things are open, and the owner has been asked about them. The app still calls itself melonDS Android there (`common/network/MelonOkHttpInterceptor.kt`), but it needs a name of its own. And the hardcore switch should go (`xml/pref_retroachievements.xml`, `isRetroAchievementsHardcoreEnabled`), because RetroAchievements has not approved this app, and hardcore unlocks from it can get an account taken off the leaderboard.
- Not tested at all: the menu over the DS's own firmware menu, RetroAchievements with a real account, the microphone choice "This device", a save folder on a real memory card.
- States have no names yet, unlike in the video.
- The screens for all settings, buttons and the cheat list are still Android's.
- The timing was measured in the simulator and says nothing about the Thor. Input latency, heat and long sessions have not been measured on any build.
- From Milestone 4: 37 published patches name no exact version and are left out. Wide 3D is the way for those games now.
- HD packs: the app cannot save a game's textures yet, so a pack author needs them from somewhere else.

## 5. Exact next step

1. **Ask the owner whether the wait itself should be fixed too,** if they have not answered yet. After a yes: in `ChoreographerVSyncFrameRenderer.onVsync`, a limit that is more than about 0.1 seconds away should count as none. Then the thread shows the last picture again at once, as it does on a panel with 120 Hz. The part `endless` of `one_panel_test.py` makes such a limit with a debugger. Add the rows of the [table in the test report](docs/TESTS.md#the-cause) to it: the picture behind the menu keeps moving, **Last problem** stays empty, and **Stop** works with **Continue where you left off** switched off. The lock from part 4 would rule out the rest. Ask before every release. A yes counts for one build only.
2. If the owner reports from the Thor, act on that first. For the library, start with `ui/romlist/LibraryPanels.kt` (panels, pad, which game is chosen) and `LibraryMenu.kt` (content of the tabs). For the menu in a game, start with `ui/menu/TabbedMenu.kt` and `EmulatorMenu.kt`. For the screens on one panel, start with `impl/layout/OnePanel.kt` and `EmulatorActivity.arrange`. For a panel that stays black or a crash while the panels change, start with `EmulatorSurfaceView.kt` and `FrameRenderCoordinator.kt`. For the sides, start with `SideLines.cpp`. For things that the game leaves out, start with `wide3d.txt` and `Widescreen.kt`. For going on after a game was left, start with `EmulatorViewModel.kt` and `FileSystemSaveStatesRepository.kt`.
3. Milestone 6 is complete with this step. Nothing after it has a go-ahead. The [table](docs/MILESTONE-6.md#what-the-video-shows) says what the owner's video shows and what comes next, Milestone 7: sharper textures and light.

For reports on the sides of a game:
- **Still wrong somewhere:** ask for the place, a photo and, if possible, a copy of the save file. The owner's copies of Phantom Hourglass and Animal Crossing are in `../my-games/`. They are for the simulator only and must never go into Git, a release or any service.
- **Things missing at the sides:** ask whether they appear late or never. The game leaves them out, so look for its limits in the owner's own copy: record the polygons it sends during a walk, find the code that decides, and add a line to `wide3d.txt`. [Update 3](docs/MILESTONE-5.md#update-3) did that for Phantom Hourglass. Never guess an address.
- **Flicker, or a menu that stays wide:** start with `SideLines.cpp` and the registers of that scene. Single pictures miss flicker. Write a log line in `SideCompositor::Use` whenever `Shown`, a reach or the kind of a line changes, play the scene and take the log out again.
- **Something wrong on the LCD itself:** compare with the software renderer. A profile with only `{"layout":1}` uses it. The `original` setting ignores the layout.
- **Too slow:** compare 3D resolutions first. The app draws a third more.

To rebuild and test from the repository root in PowerShell:

```powershell
$env:JAVA_HOME = (Get-Item ../jdk-21*).FullName
$env:ANDROID_HOME = (Get-Item ../sdk).FullName
$env:GRADLE_USER_HOME = (Resolve-Path ../gradle-cache).Path
.\gradlew.bat --max-workers=4 :app:assembleGitHubProdDebug :app:testGitHubProdDebugUnitTest :app:assembleGitHubProdDebugAndroidTest
python -B tools/widescreen/test_widescreen.py
python -B tools/states/test_states.py
python -B tools/widescreen/scene_test.py emulator-5584
python -B tools/menu/menu_test.py emulator-5584
python -B tools/menu/one_panel_test.py emulator-5584
python -B tools/menu/library_test.py emulator-5584
python -B tools/states/resume_test.py emulator-5584
python -B tools/states/resume_test.py emulator-5584 --beside
```

The Python lines need the simulator. The last six also need the installed app and `adb shell "wm size 1920x1080; wm density 260"`, and they refuse to run on a real device. Run them one after the other, because they share the one display. `library_test.py` takes about 15 minutes. It also runs in parts, for example `cards pad`. The part `stuck` of `one_panel_test.py` uses the debugger from `JAVA_HOME`.

## Notes

### Working with the simulator

- **If the simulator freezes or ends with code 5,** an overlay program such as RivaTuner Statistics Server is running on the PC and has put its DLL into it. `python -B tools/start_simulator.py` starts the simulator without such hooks. The other program can stay open.
- The script leaves the virtual device as it is, so every start begins with an old build of the app and a second display of 800x600. Install the current APK, push the scenes and run `settings delete global overlay_display_devices` first. If many checks fail at once, see whether the right build is installed.
- Start Twinleaf33 with `-gpu host`. With software GLES it only has ES 3.0, and OpenGL 3D and packs are off. Guest ANGLE crashes this image. The simulator has ES 3.1 and the Thor has ES 3.2.
- A build for one ABI (`-Pandroid.injected.build.abi=x86_64`) lands in `app/build/intermediates/apk/`, not in `outputs`, and needs `adb install -t`. Never ship that APK.
- `settings put global overlay_display_devices 800x600/180` adds a second display. Delete the setting afterwards. The app remembers its lower display by name and size, so assign a display of another size again with **Assign displays**. Use 1240x1080/320 and `wm size 1920x1080` for the panels of the Thor.
- `uiautomator dump` works only once at a time. Two scripts beside each other end in empty dumps.
- Debug builds have two launcher entries. Start the library with `am start -n io.github.aquabender.twinleaf.dev/me.magnum.melonds.ui.romlist.RomListActivity`.
- `input keyevent` is too short for the test scenes most of the time, but not always. Use `input keyevent --longpress`, and press nothing that the scene should not see.
- The parts `crash` and `stuck` end the app on purpose, so Android's crash log has entries of them. `adb shell am clear-exit-info --user all io.github.aquabender.twinleaf.dev` makes the app forget them.
- After an app hung, `dumpsys window` repeats the state from that moment for two hours, below the current one. The tests ask `dumpsys window displays` for the window in front, which only has the current one.
- The upper panel shines through the picture of the second display, with its clock. Compare only what lies below the status bar.
- The window with the second display covers the upper left of the first one, about 620x540 pixels, and a finger does nothing there. Use the pad for what lies below it.
- The sound of a game starts about 0.1 seconds before the game itself. Before that there is no place to save and nothing to press.
- `kill -SEGV` from outside does nothing while a game runs, because the core has its own handler for that signal. `run-as io.github.aquabender.twinleaf.dev kill -ABRT <pid>` ends it like a crash in native code.
- `connectedAndroidTest` needs files that are not in the offline Gradle cache. Install both APKs and run `adb shell am instrument -w io.github.aquabender.twinleaf.dev.test/androidx.test.runner.AndroidJUnitRunner` instead.

### Publishing a release

Only when the owner asks. `gh` is not installed on this PC, so every release since part 3 of Milestone 3 was published with a git push and a [one-off GitHub Actions job](https://github.com/aquabender/dsEmuRemastered/actions/runs/52415556570):

1. Make a new Git repository outside this one with `core.autocrlf` set to false. Add the release files, SHA256.txt, notes.md and a workflow with `permissions: contents: write`.
2. Let the workflow run on pushes to a temporary branch such as `publish/m6-part-2`. It runs `sha256sum --check --strict SHA256.txt`, then `gh release create <tag> --repo "$GITHUB_REPOSITORY" --target <commit> --prerelease --title <title> --notes-file notes.md <files>` with `GH_TOKEN: ${{ github.token }}`.
3. Push only that branch. Read the files back from the public links, compare the hashes and delete the branch.

The inherited main.yaml runs on every push, and release.yaml on every new tag unless a GitHub Actions job made it. Both fail at "Setup Android SDK" in this repository. They do not affect the app or the releases.
