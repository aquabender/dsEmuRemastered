# Twinleaf DS · Milestone 5, update 2

## 1. What changed and why

The owner asked for tests of Wide 3D with more games that have no patch, and supplied their own copy of Animal Crossing: Wild World (USA, Rev 1). Four faults showed up in the simulator. The fixes are general rules and not numbers for one game. [Milestone 5](docs/MILESTONE-5.md#update-2) has the reasons:

- **A menu that covers the LCD closes the sides at once.** They flashed for a quarter of a second before.
- **A closing circle that is made with a window of the DS goes on beside the LCD** in its shape, and also when it opens.
- **In a black scene the smallest thing opens the sides,** so nothing is cut at the old border in dark rooms.
- **A surface that is drawn a second time at the same depth is complete.** The OpenGL renderer now allows the same difference in depth as the DS. This also brings back shadows in Phantom Hourglass, with widescreen on and off.

This is tested in the simulator only. The owner approved it, and it was published on 2026-12-27 as [twinleaf-m5-update-2-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-update-2-debug), the newest release. There is no report from the Thor on it yet, and none on [part 2 of Milestone 6](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-2-debug), where a game goes on where it was left. The menu with tabs from part 1 and update 1 of Milestone 5 are confirmed on the owner's Thor.

The owner wants the look and the features of a [video](https://www.youtube.com/watch?v=MwtOv53ZTH8) about another DS emulator. [docs/MILESTONE-6.md](docs/MILESTONE-6.md) has the plan.

## 2. Files

The app code is at 7948412d on `thor-dual-screen`. Later commits only change documents.

Changed in this release. The one before is built from 65cf159e:

- **C++:** in `app/src/main/cpp/renderer/`: `SideLines.cpp` and `SideLines.h` (what a line of the LCD says about the space beside it, `EndCircle`, `SideSwitch`), `SideCompositor.cpp` (uses it), `WideView.cpp` and `WideView.h` (whether a scene has a color where the game draws nothing), `GPU3D_OpenGL.cpp` (`WithMargin`).
- **CMake:** `app/CMakeLists.txt` adds a line to the copy of the core's `GPU2D_Soft.cpp`. It marks where a window hides the 3D layer.
- **Kotlin, JNI, Gradle, shaders and resources:** no change.
- **Tests:** `tools/panel-test/isle.c` and its README, `tools/widescreen/scene_test.py`, `tools/widescreen/wideview_test.cpp`.

Going on where a game was left, in the release before:

- **C++ and JNI:** `app/src/main/cpp/StateFit.cpp` and `StateFit.h` compare a state with the loaded game. `MelonDSAndroidJNI.cpp` starts a game from a state, writes the save files at once and guards the shutdown. `EmulatorMessageQueueJNI.cpp` sends each message in one piece.
- **Kotlin:** `ui/emulator/EmulatorViewModel.kt` (`startRom`, `save`, `endGame`, `launchAlone`), `EmulatorActivity.kt`, `EmulatorMenu.kt`, `SavingReceiver.kt`, `impl/FileSystemSaveStatesRepository.kt`, `impl/emulator/AndroidEmulatorManager.kt`, `impl/emulator/EmulatorMessageQueue.kt`, `impl/emulator/SramProvider.kt`.

## 3. Build status

Passing for arm64-v8a, armeabi-v7a and x86_64. APK SHA-256 `7ea8711026d064712093105139a6e3fa8b959e57bcc1f222585188a4ca4245ff`, same signer as before, versionCode 40, built from 7948412d. The local package is `../Milestone-5-update-2/`. The files of the release were read back from the public links, and their hashes match.

Passed with this APK: 59 JVM tests, 8 instrumentation tests, 139, 90,750 and 86 native checks, 16 checks of `scene_test.py`, 46 of `menu_test.py`, and 58 of `resume_test.py` for each of two save folders. See the [test report](docs/TESTS.md#milestone-5-update-2--animal-crossing).

## 4. Known bugs and open points

- There is no report from the Thor about part 2 of Milestone 6, the patches of Milestone 4 or this build. The owner has [this list](docs/TESTS.md#thor-verification-7) of checks for this build and part 2.
- In Phantom Hourglass the sides are confirmed on the Thor on land. The Temple of the Ocean King, the sea and everything later are open. Animal Crossing was only seen in the simulator, without the neighbors' houses, walks in the rain and fishing. No other commercial game has been run.
- In Phantom Hourglass a closing circle can be cut straight at the old border by up to six pixels for one game frame. In Animal Crossing the circle is only known from its arcs on the LCD, so its edge can look a little straight while it just touches the left and right border. A game that draws the black around its circle as a plain 2D layer would keep bright sides until the circle has left the borders. Neither of the two games does that.
- A game that leaves out what lies beside the LCD has gaps there, or things appear late, like single small trees at the horizon in Animal Crossing. The app cannot see that from the outside.
- 3D surfaces that cross the old border are shaded slightly differently in the middle, because they are now cut further out.
- A sky made of several flat pieces does not go on at the sides. A game that only shows a stored copy of its 3D picture stays 4:3. A game that draws two halves of one scene in alternate frames could flicker at the sides. No test covers that.
- The hardware's box test also uses the wider cut, so a game that asks it can send more than on a DS. Its polygon and corner counters include the sides.
- Going on is off in hardcore mode and in DSi mode. A state from a version of the core with another format is not used, and then the game starts from the beginning.
- When the app closes, it waits at most five seconds for the storage. A place that takes longer can be lost, and then the game starts from the beginning.
- After going on where a game was left, a half-finished counter inside an achievement starts again. The state is loaded before the achievements are.
- RetroAchievements works in casual mode, also with widescreen. That was [tried with a stand-in for the server](docs/TESTS.md#retroachievements). Two things are open, and the owner has been asked about them. The app still calls itself melonDS Android there (`common/network/MelonOkHttpInterceptor.kt`), but it needs a name of its own. And the hardcore switch should go (`xml/pref_retroachievements.xml`, `isRetroAchievementsHardcoreEnabled`), because RetroAchievements has not approved this app, and hardcore unlocks from it can get an account taken off the leaderboard.
- Not tested at all: the menu over the DS's own firmware menu, RetroAchievements with a real account, the microphone choice "This device", a save folder on a real memory card.
- States have no names yet, unlike in the video.
- The profile page is still there for games that are not running. It goes away in step 5. The screens for all settings, buttons and the cheat list are still Android's.
- The timing was measured in the simulator and says nothing about the Thor. Input latency, heat and long sessions have not been measured on any build.
- From Milestone 4: 37 published patches name no exact version and are left out. Wide 3D is the way for those games now.
- HD packs: the app cannot save a game's textures yet, so a pack author needs them from somewhere else.

## 5. Exact next step

1. The owner tests this release on their Thor. They have a [list of eleven checks](docs/TESTS.md#thor-verification-7), which is also in the release notes: seven for Wide 3D and four for going on where a game was left. Ask for the result before you start the next part, unless they ask for that part themself. Ask before every release. A yes counts for one build only.
2. If the owner reports from the Thor, act on that first. For the sides, start with `SideLines.cpp`. For going on after a game was left, start with `EmulatorViewModel.kt`. For the menu, start with `ui/menu/TabbedMenu.kt` (pad, touch, panels) and `EmulatorMenu.kt` (content).
3. After that comes step 5 of [the plan](docs/MILESTONE-6.md#steps): the library with cards, and the same tabs for a game that is not running. The parts in `ui/menu/` are made for that. Start with `ui/romlist/RomListFragment.kt` and `LibraryPanels.kt`. `profiles/ProfileActivity.kt` goes away at the end.

For reports on the sides of a game:
- **Still wrong somewhere:** ask for the place, a photo and, if possible, a copy of the save file. The owner's copies of Phantom Hourglass and Animal Crossing are in `../my-games/`. They are for the simulator only and must never go into Git, a release or any service.
- **Things missing at the sides:** ask whether they appear late or never. The game leaves them out, so look for its camera number in the owner's own copy. Never guess an address.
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
python -B tools/states/resume_test.py emulator-5584
python -B tools/states/resume_test.py emulator-5584 --beside
```

The Python lines need the simulator. The last four also need the installed app and `adb shell wm size 1920x1080`, and they refuse to run on a real device. Run them one after the other, because they share the one display.

## Notes

### Working with the simulator

- Start Twinleaf33 with `-gpu host`. With software GLES it only has ES 3.0, and OpenGL 3D and packs are off. Guest ANGLE crashes this image. The simulator has ES 3.1 and the Thor has ES 3.2.
- A build for one ABI (`-Pandroid.injected.build.abi=x86_64`) lands in `app/build/intermediates/apk/`, not in `outputs`, and needs `adb install -t`. Never ship that APK.
- `settings put global overlay_display_devices 800x600/180` adds a second display. Delete the setting afterwards. The app remembers its lower display by name and size, so assign a display of another size again with **Assign displays**. Use 1240x1080/320 and `wm size 1920x1080` for the panels of the Thor.
- Debug builds have two launcher entries. Start the library with `am start -n io.github.aquabender.twinleaf.dev/me.magnum.melonds.ui.romlist.RomListActivity`.
- `input keyevent` is too short for the test scenes most of the time, but not always. Use `input keyevent --longpress`, and press nothing that the scene should not see.
- `connectedAndroidTest` needs files that are not in the offline Gradle cache. Install both APKs and run `adb shell am instrument -w io.github.aquabender.twinleaf.dev.test/androidx.test.runner.AndroidJUnitRunner` instead.

### Publishing a release

Only when the owner asks. `gh` is not installed on this PC, so every release since part 3 of Milestone 3 was published with a git push and a [one-off GitHub Actions job](https://github.com/aquabender/dsEmuRemastered/actions/runs/52048978061):

1. Make a new Git repository outside this one with `core.autocrlf` set to false. Add the release files, SHA256.txt, notes.md and a workflow with `permissions: contents: write`.
2. Let the workflow run on pushes to a temporary branch such as `publish/m6-part-2`. It runs `sha256sum --check --strict SHA256.txt`, then `gh release create <tag> --repo "$GITHUB_REPOSITORY" --target <commit> --prerelease --title <title> --notes-file notes.md <files>` with `GH_TOKEN: ${{ github.token }}`.
3. Push only that branch. Read the files back from the public links, compare the hashes and delete the branch.

The inherited main.yaml runs on every push, and release.yaml on every new tag unless a GitHub Actions job made it. Both fail at "Setup Android SDK" in this repository. They do not affect the app or the releases.
