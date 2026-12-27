# Twinleaf DS · Milestone 5, update 3

## 1. What changed and why

On 2026-12-27 the owner tried [update 2](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-update-2-debug) on their Thor. It also contains part 2 of Milestone 6. They named two faults, both in Phantom Hourglass, and wrote "Everything else is good". Both are fixed now:

- **"It says could not be continued from where I left off".** The new state was written over the old one, so ending the app in between lost both. Now it goes to the app's own storage first, replaces the one before only when it is complete, and is then copied to the folder of the states. Stop does not wait for that folder. An app that was ended within three seconds after going on also made the next start refuse a good state. Now only a crash counts, and the app asks instead of starting over by itself. See [Milestone 6](docs/MILESTONE-6.md#continue-where-you-left-off).
- **"Bushes and trees still kinda disappear when I go to certain positions".** The game itself leaves out what lies outside of its own 4:3 view. While Wide 3D is on, the app moves these limits of the game outwards. The numbers are in a new list, one line for each exact version of a game. See [Milestone 5](docs/MILESTONE-5.md#update-3).

This is tested in the simulator only. The owner approved the build, and it was published on 2026-12-27 as [twinleaf-m5-update-3-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-update-3-debug), the newest release. **There is no report from the Thor on it yet.**

The owner wants the look and the features of a [video](https://www.youtube.com/watch?v=MwtOv53ZTH8) about another DS emulator. [docs/MILESTONE-6.md](docs/MILESTONE-6.md) has the plan.

## 2. Files

The app code is at 3ac0ad51 on `thor-dual-screen`. Later commits only change documents.

Changed since update 2, which is built from 7948412d:

- **Kotlin, the lost place:** `impl/FileSystemSaveStatesRepository.kt` (`saveRomLeftOffState`, `deliverRomLeftOffState`), `impl/system/CrashWatch.kt` (new), `ui/emulator/EmulatorViewModel.kt` (`startRom`, `ask`, `save`, `savePlace`, `endGame`, `launchAlone`), `ui/emulator/EmulatorActivity.kt` (`showCrashedLastTimeDialog`, `askWhetherToContinue`, `onPause`), `ui/emulator/model/EmulatorState.kt`, `EmulatorOverlay.kt`, `domain/repositories/SaveStatesRepository.kt`, `SettingsRepository.kt`, `impl/SharedPreferencesSettingsRepository.kt`, `di/MelonModule.kt`.
- **Kotlin, the trees:** `Widescreen.kt` (`parseWorld`, `findWorld`, `with`), `GraphicsChoice.kt`, a comment in `MelonEmulator.kt`.
- **C++:** `app/src/main/cpp/renderer/Widescreen.cpp` and `Widescreen.h`. The patch runner also works with numbers that do not change the shape of the picture.
- **JNI, Gradle, CMake and shaders:** no change.
- **Assets and resources:** `app/src/main/assets/wide3d.txt` (new), `res/values/strings.xml`.
- **Tests:** `LeftOffStateTest.kt` (new, on the device), `WidescreenTest.kt`, `tools/states/resume_test.py`, `tools/widescreen/scene_test.py`, `tools/widescreen/widescreen_test.cpp`, `tools/panel-test/isle.c`, `build.py` and its README.

## 3. Build status

Passing for arm64-v8a, armeabi-v7a and x86_64. APK SHA-256 `6475d2ddc37c497f4bdc18946ccd1a701d1ff5d8b0d4ddd85d9d0325210438d6`, same signer as before, versionCode 40, built from 3ac0ad51. The local package is `../Milestone-5-update-3/`. The files of the release were read back from the public links, and their hashes match.

Everything passes on this build: 62 JVM tests, 15 instrumentation tests, 19 checks of `scene_test.py`, 46 of `menu_test.py` and 70 of `resume_test.py`, the last ones both with the states in the app's own folder and beside the games. With widescreen off, five test scenes are identical to update 2, pixel by pixel.

The native part, the assets and the resources are byte-identical to the build from 324f176c. That one passed the 145, 90,750 and 86 native checks and was compared with update 2 in 61 saved places of Phantom Hourglass and 28 of Animal Crossing, in walks and in the first film. The [test report](docs/TESTS.md#milestone-5-update-3--a-lost-place-and-missing-trees) has the details.

## 4. Known bugs and open points

- There is no report from the Thor about this build or the patches of Milestone 4. Which of the two weak points led to the message on the Thor cannot be told. A place that an older build has cut off stays damaged, so the message can come up one more time after this update.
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
- The profile page is still there for games that are not running. It goes away in step 5. The screens for all settings, buttons and the cheat list are still Android's.
- The timing was measured in the simulator and says nothing about the Thor. Input latency, heat and long sessions have not been measured on any build.
- From Milestone 4: 37 published patches name no exact version and are left out. Wide 3D is the way for those games now.
- HD packs: the app cannot save a game's textures yet, so a pack author needs them from somewhere else.

## 5. Exact next step

1. The owner tests this release on their Thor. They have [four checks](docs/TESTS.md#thor-verification-8), which are also in the release notes. Ask for the result before you start the next part, unless they ask for that part themself. Ask before every release. A yes counts for one build only.
2. If the owner reports from the Thor, act on that first. For the sides, start with `SideLines.cpp`. For things that the game leaves out, start with `wide3d.txt` and `Widescreen.kt`. For going on after a game was left, start with `EmulatorViewModel.kt` and `FileSystemSaveStatesRepository.kt`. For the menu, start with `ui/menu/TabbedMenu.kt` (pad, touch, panels) and `EmulatorMenu.kt` (content).
3. After that comes step 5 of [the plan](docs/MILESTONE-6.md#steps), once the owner says so: the library with cards, and the same tabs for a game that is not running. The parts in `ui/menu/` are made for that. Start with `ui/romlist/RomListFragment.kt` and `LibraryPanels.kt`. `profiles/ProfileActivity.kt` goes away at the end.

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

Only when the owner asks. `gh` is not installed on this PC, so every release since part 3 of Milestone 3 was published with a git push and a [one-off GitHub Actions job](https://github.com/aquabender/dsEmuRemastered/actions/runs/52141148103):

1. Make a new Git repository outside this one with `core.autocrlf` set to false. Add the release files, SHA256.txt, notes.md and a workflow with `permissions: contents: write`.
2. Let the workflow run on pushes to a temporary branch such as `publish/m6-part-2`. It runs `sha256sum --check --strict SHA256.txt`, then `gh release create <tag> --repo "$GITHUB_REPOSITORY" --target <commit> --prerelease --title <title> --notes-file notes.md <files>` with `GH_TOKEN: ${{ github.token }}`.
3. Push only that branch. Read the files back from the public links, compare the hashes and delete the branch.

The inherited main.yaml runs on every push, and release.yaml on every new tag unless a GitHub Actions job made it. Both fail at "Setup Android SDK" in this repository. They do not affect the app or the releases.
