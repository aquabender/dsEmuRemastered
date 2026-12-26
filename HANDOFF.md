# Twinleaf DS · Milestone 6, part 1

## 1. What changed and why

The owner wants the look and the features of a [video](https://www.youtube.com/watch?v=MwtOv53ZTH8) about another DS emulator. [docs/MILESTONE-6.md](docs/MILESTONE-6.md) has the plan. Its steps 1 to 3 are done and tested in the simulator:

- One menu with nine tabs replaces the quick menu and its lists. It opens on the lower panel with L3, and the game stays visible on the upper one. It works with the pad and by touch.
- Every change counts at once. A paused game draws a few frames, so that the change is visible.
- States are saved, loaded and deleted inside the menu. The last played games start from there. The stylus stick has a live picture.
- **Sound fix.** In Milestone 5 and its update 1, a new volume or sound delay during a game leaves the game silent until the next pause. The core opened a new sound stream, and nothing started it.

The new menu is published as [twinleaf-m6-part-1-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-1-debug). It waits for the owner's check on the Thor, and so does [update 1 of Milestone 5](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-update-1-debug).

## 2. Files

Sources are at 224dc764 on `thor-dual-screen`. Later commits only change documents and the test tool.

- **C++ and JNI:** `app/src/main/cpp/MelonDSAndroidJNI.cpp`. `drawWhilePaused`, a lock between frames and states, a lock for the sound stream, `startAudio` after new settings.
- **Kotlin, parts of the menu:** `ui/menu/MenuControls.kt`, `MenuCursor.kt`, `MenuFrame.kt`, `PageBuilder.kt`, `TabbedMenu.kt`.
- **Kotlin, what is on the tabs:** `ui/emulator/EmulatorMenu.kt`, wired in `EmulatorActivity.kt` and `EmulatorViewModel.kt`. Also `model/ToastEvent.kt`, `model/EmulatorOverlay.kt`, `model/EmulatorUiEvent.kt`, `render/ExternalPresentation.kt`.
- **Kotlin, profiles and look:** `profiles/TwinUi.kt`, `CartInfo.kt`, `StickPreview.kt`, `GameProfile.kt`, `ProfileStore.kt`, `ProfileActivity.kt`, `Widescreen.kt`, `ui/romlist/RomListFragment.kt`.
- **Kotlin, bridge:** `MelonEmulator.kt`, `domain/services/EmulatorManager.kt`, `impl/emulator/AndroidEmulatorManager.kt`.
- **Kotlin, panels:** `impl/layout/ThorSettings.kt`. Panels → Both keeps the assignment of the panels.
- **Resources:** `drawable/menu_*.xml`, one new string.
- **Removed:** `ui/emulator/QuickMenu.kt`, `PauseMenuOption.kt`, `model/PauseMenu.kt`, `firmware/FirmwarePauseMenuOption.kt`, `rom/RomPauseMenuOption.kt`, `rom/SaveStateAdapter.kt`, `layout/item_save_state_slot.xml`.
- **Tests:** `app/src/test/java/me/magnum/melonds/MenuTest.kt`, `tools/menu/menu_test.py`.
- **Gradle and CMake:** no change.

## 3. Build status

Passing for arm64-v8a, armeabi-v7a and x86_64. APK SHA-256 `292c2982302a6e27916c940f5c1df5218629a50f12742cbd3c95045162090913`, same signer as before, versionCode 40. The local package is `../Milestone-6-part-1/`, and the published files are byte-identical to it.

Passed on this source: 59 JVM tests, 8 instrumentation tests, 139 and 25,682 native checks, 10 checks of `scene_test.py`, 46 checks of `menu_test.py`. Ten pictures of the older scenes are identical to Milestone 4. See the [test report](docs/TESTS.md#milestone-6-part-1--one-menu-with-tabs).

## 4. Known bugs and open points

- **The new menu has not been seen on a Thor.** Open are the text size on its lower panel, its own pad and its touch.
- Not tested at all: the menu over the DS's own firmware menu, RetroAchievements and hardcore mode in the menu, the microphone choice "This device".
- The profile page is still there for games that are not running. It goes away in step 5.
- The screens for all settings, buttons and the cheat list are still Android's.
- Update 1 has not been confirmed on the Thor. In Phantom Hourglass only the part from the beginning to the mountain cave has been seen. The Temple of the Ocean King, the sea and everything later are open. No other commercial game has been run, and Milestone 4 has no report yet.
- For one game frame a closing circle can be cut straight at the old border by up to six pixels.
- A game that draws the mask of its circle as a 2D layer would keep bright sides. No such game has been seen.
- A game that leaves out what lies beside the LCD has gaps there, or things appear late. The app cannot see that from the outside.
- 3D surfaces that cross the old border are shaded slightly differently in the middle, because they are now cut further out.
- A sky made of several flat pieces does not go on at the sides. A game that only shows a stored copy of its 3D picture stays 4:3. A game that draws two halves of one scene in alternate frames could flicker at the sides. No test covers that.
- The hardware's box test also uses the wider cut, so a game that asks it can send more than on a DS. Its polygon and corner counters include the sides.
- The timing was measured in the simulator and says nothing about the Thor. Input latency, heat and long sessions have not been measured on any build.
- From Milestone 4: 37 published patches name no exact version and are left out. Wide 3D is the way for those games now.
- HD packs: the app cannot save a game's textures yet, so a pack author needs them from somewhere else.

## 5. Exact next step

1. If the owner reports from the Thor, act on that first. For the menu start with `ui/menu/TabbedMenu.kt` (pad, touch, panels) and `EmulatorMenu.kt` (content).
2. Else start step 4 of [the plan](docs/MILESTONE-6.md#steps), a state on exit: save a state when a game is left, offer it at the next start, and warn if the save file is newer. Then step 5, the library with the same tabs.
3. Ask the owner before every release. Their yes counts for one build only.

For reports on Phantom Hourglass:
- **Still wrong somewhere:** ask for the place, a photo and, if possible, a copy of the save file. The owner's copy of the game is in `../my-games/`. It is for the simulator only and must never go into Git, a release or any service.
- **Things missing at the sides:** ask whether they appear late or never. The game leaves them out, so look for its camera number in the owner's own copy. Never guess an address.
- **Flicker, or a menu that stays wide:** start with `SideLines.cpp` and the registers of that scene.
- **Too slow:** compare 3D resolutions first. The app draws a third more.

To rebuild and test from the repository root in PowerShell:

```powershell
$env:JAVA_HOME = (Get-Item ../jdk-21*).FullName
$env:ANDROID_HOME = (Get-Item ../sdk).FullName
$env:GRADLE_USER_HOME = (Resolve-Path ../gradle-cache).Path
.\gradlew.bat --max-workers=4 :app:assembleGitHubProdDebug :app:testGitHubProdDebugUnitTest :app:assembleGitHubProdDebugAndroidTest
python -B tools/widescreen/test_widescreen.py
python -B tools/widescreen/scene_test.py emulator-5584
python -B tools/menu/menu_test.py emulator-5584
```

The last three lines need the simulator. The last two also need the installed app and `adb shell wm size 1920x1080`, and they refuse to run on a real device.

## Notes

### Working with the simulator

- Start Twinleaf33 with `-gpu host`. With software GLES it only has ES 3.0, and OpenGL 3D and packs are off. Guest ANGLE crashes this image. The simulator has ES 3.1 and the Thor has ES 3.2.
- A build for one ABI (`-Pandroid.injected.build.abi=x86_64`) lands in `app/build/intermediates/apk/`, not in `outputs`, and needs `adb install -t`. Never ship that APK.
- `settings put global overlay_display_devices 800x600/180` adds a second display. Delete the setting afterwards. The app remembers its lower display by name and size, so assign a display of another size again with **Assign displays**. Use 1240x1080/320 and `wm size 1920x1080` for the panels of the Thor.
- Debug builds have two launcher entries. Start the library with `am start -n io.github.aquabender.twinleaf.dev/me.magnum.melonds.ui.romlist.RomListActivity`.
- `input keyevent` is too short for the test scenes. Use `input keyevent --longpress`.
- `connectedAndroidTest` needs files that are not in the offline Gradle cache. Install both APKs and run `adb shell am instrument -w io.github.aquabender.twinleaf.dev.test/androidx.test.runner.AndroidJUnitRunner` instead.

### Publishing a release

Only when the owner asks. `gh` is not installed on this PC, so every release since part 3 of Milestone 3 was published with a git push and a [one-off GitHub Actions job](https://github.com/aquabender/dsEmuRemastered/actions/runs/51944587160):

1. Make a new Git repository outside this one with `core.autocrlf` set to false. Add the release files, SHA256.txt, notes.md and a workflow with `permissions: contents: write`.
2. Let the workflow run on pushes to a temporary branch such as `publish/m6-part-1`. It runs `sha256sum --check --strict SHA256.txt`, then `gh release create <tag> --repo "$GITHUB_REPOSITORY" --target <commit> --prerelease --title <title> --notes-file notes.md <files>` with `GH_TOKEN: ${{ github.token }}`.
3. Push only that branch. Read the files back from the public links, compare the hashes and delete the branch.

The inherited main.yaml runs on every push, and release.yaml on every new tag unless a GitHub Actions job made it. Both fail at "Setup Android SDK" in this repository. They do not affect the app or the releases.
