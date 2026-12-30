# Twinleaf DS · Milestone 8, part 1, update 1

## 1. What changed and why

The newest release is [twinleaf-m8-part-1-update-1-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-1-update-1-debug): [update 1](docs/MILESTONE-8.md#update-1--thinner-letters) of part 1 of [Milestone 8](docs/MILESTONE-8.md#smooth-letters). It only makes the smooth letters less bold, which the owner asked for after seeing [part 1](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-1-debug). Update 1 was tested in the simulator. Part 1 was also tested with five games on the owner's Thor, there in the test app. **The owner has not reported on either from normal play yet, and their own app on the Thor may still have twinleaf-m7-update-1-debug.**

What part 1 brought:

- **Graphics → Letters** has Original and Smooth for every game. The app reads the letters from the file of the game, draws them again with the typeface of the device, and puts them in the place of the old ones on the finished 2D screens. Place, size, thickness and color stay.
- It knows two kinds of fonts: NFTR, the format of Nintendo's own tools, and the one of Animal Crossing: Wild World. In every other game, the row says that the letters stay as they are.
- It is off at first, and then the picture is the same as before, pixel by pixel.
- HD packs already had a search for letters on the screens. It is shared now, looks only at lines that have changed, and two faults of it are gone.

**A rule of the owner since 2026-12-29:** ask them five questions about what you are going to code before you start anything new, and start after the answers. The [plan](docs/MILESTONE-8.md#the-owners-answers) has the five answers for this milestone. They also cover part 2, the textures tab.

## 2. Files

Update 1 changed one line of code in the app since part 1 (twinleaf-m8-part-1-debug, app code 004053c1): the size of the pen in `app/src/main/cpp/renderer/TypefacePen.cpp`. The tests in `tools/letters/letter_test.cpp` and `tools/letters/scene_test.py` changed with it.

Part 1 changed these files since the release before it (twinleaf-m7-update-1-debug, app code 17b1ae81):

- **Gradle:** `app/build.gradle.kts` (`-PtestApp` and `-PplainEmulator` for tests on a real device; the normal build is the same).
- **CMake:** `app/CMakeLists.txt` (the new files, one more line in the copy of the core's geometry code, more optimization for the two pens and the search).
- **JNI:** `app/src/main/cpp/MelonDSAndroidJNI.cpp` (`setLetters`, `getKnownLetters`, `getDrawnLetters`), `app/src/main/cpp/MelonDSAndroidInterface.cpp`, new `app/src/main/cpp/LetterOutlines` (asks Kotlin for the outline of a character).
- **C/C++**, in `app/src/main/cpp/renderer/`: new `GameFonts` (reads the fonts), `GameLetters` (what their colors mean), `TypefacePen` (draws a letter with the outline from the device's typeface), `LetterPen` and `SoftPen` (draw thin and soft letters from their pixels, where the typeface does not fit), `SmoothLetters` (the choice, and when to read), `ScreenLetters` (puts the letters of packs and games on the screens). Changed: `GlyphFinder` (the search), `PackCompositor` (gave its letters away) and `GPU_OpenGL.cpp` (calls the new part). The core did not change.
- **Kotlin:** new `common/LetterOutlines.kt` (also in `app/proguard-rules.pro`), `MelonEmulator.kt`, `profiles/GameProfile.kt`, `profiles/GraphicsChoice.kt`, `profiles/ProfileStore.kt`, `ui/menu/GameMenu.kt`, `ui/emulator/EmulatorActivity.kt`, `ui/emulator/EmulatorMenu.kt`, `ui/emulator/EmulatorViewModel.kt`, `ui/romlist/LibraryMenu.kt`.
- **Tests and tools:** new `tools/letters/`, the scene Prism Letters in `tools/panel-test/` (`letters.c`, `letters_art.py`, `letters.bin`, `letters.files`), `tools/device/speed_test.py` and `app/src/testApp/`. Changed: `tools/menu/library_test.py` (nine scenes now), `tools/packs/glyph_test.cpp`, `tools/check_shaders.py`, `GraphicsChoiceTest.kt`. New: `LetterOutlinesTest.kt` (runs on a device).

## 3. Build status

Passing. It is built for all processor types from e86ddd37, SHA-256 `d53c25d804aedfacb507ac45fc2c7a9ec9fd6b9d303d3d3c1882b32055d41d5f`. The local package is `../Milestone-8-part-1-update-1/`.

Every test passed on this file: 86 unit tests, 52 shaders, the tests of the older milestones, `tools/letters/test_letters.py`, and `tools/letters/scene_test.py` with all its checks. While the choice is Original, every still picture is the same as in the published build. The [test report](docs/TESTS.md#milestone-8-part-1-update-1--thinner-letters) has all numbers. Those from the owner's Thor belong to [part 1](docs/TESTS.md#milestone-8-part-1--smooth-letters).

## 4. Known bugs and open points

- **Smooth letters:** texts that are pictures, that a game fades, or that belong to the 3D world keep their pixels. So do letters that touch each other. A shadow that a game makes by writing the same text twice stays behind the smooth letter. Very small, dense signs can look full. Two fonts that are bold in the game look thinner than there. One letter can keep its old look for one picture. See the [list](docs/MILESTONE-8.md#smooth-letters).
- **What smooth letters cost:** on the owner's Thor, 0.2 to 0.4 ms more processor time per picture with text in four games, and 0.9 ms in a race of Mario Kart DS, where everything moves. The power changes by 0.1 W at most, and two measurements of the same thing differ by up to 0.16 W. A new page of text costs 1.5 ms once.
- **Sharper textures and light cost about 0.7 W on the Thor** when all of them are on Strong at 4×, measured in one place of each of the two games. The graphics chip is then busy for 33 to 40 percent of the time. Heavier places and the battery in daily use are open.
- The second line of Speed works on the Thor on battery: the owner read 11.6 ms per picture, 2.5 W and 27 °C there. How long the battery lasts is not known.
- **Sun shadows cannot fit every game.** The sun also shines at night, in caves and in houses. What a game does not send throws no shadow, and the round shadows that games draw themselves stay. See the [list](docs/MILESTONE-7.md#sun-shadows).
- With 3D on both screens, every second picture of a screen comes from the memory of the DS, in the small size of the DS. That was always so. The light is in both kinds of picture.
- **Sharper textures:** films, textures above 512 pixels and flat pictures in their own size keep their squares on purpose. Where a game puts two ground pieces with different pictures side by side, the break of the DS stays and can stand out more.
- Which part of the Thor's Android names a time limit that never comes is not known, and nobody has measured how often it does. The simulator never does it by itself, so a debugger has to do it there. **Stop** in hardcore mode and in DSi mode was not tried in that moment. It takes the same way as with **Continue where you left off** switched off, and that is tested.
- The owner did not go through the checks of part 4 and of its update 1 one by one, and there is no report about the patches of Milestone 4. Which of two weak points led to the message "could not continue" on the Thor cannot be told. A place that an older build has cut off stays damaged, so the message can come up one more time.
- **One panel:** a small 3D screen in the corner has no wide sides, and the menu says so. Side by side with a turn of 90° or 270° is small on a wide panel. A device that never had a second display keeps the layout editor of melonDS and only gets the menu beside the game. The menu beside the game does not look for a cutout of the display on the side of the picture.
- With two panels, Reset and Stop are below up to three rows of cards in the Games tab after many games. Beside the game on one panel they are right below the running game. The same order could be used for two panels.
- `res/drawable-xhdpi/logo_splash.png` from upstream is not used any more.
- **The numbers for trees and bushes fit only the USA version of Phantom Hourglass.** The way works for any game, but every version of a game needs its own line in `wide3d.txt`, found with a copy of that game. The European and the Japanese version are not covered.
- In Phantom Hourglass the sides are confirmed on the Thor on land. The Temple of the Ocean King, the sea and everything later are open, also for the new limits. The sea is drawn by another part of the game (around 021014FC), and nobody has looked for its limits. For Animal Crossing the owner had a list of checks and reported no fault. Spirit Tracks, Mario Kart DS and Professor Layton have only been run for the letters, and nobody has looked at their sides with Wide 3D yet.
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

1. **Ask the owner what comes next**, if they have not said it: the textures tab, or a small redesign of the menus after their [video](docs/MILESTONE-6.md). They brought up the redesign on 2026-12-30. It needs five questions before any code.
2. **Go on with [Milestone 8](docs/MILESTONE-8.md), part 2, the textures tab** with its export. The owner's five answers cover it. It gets its own release.
3. If the owner reports from the Thor on the [list of checks](docs/TESTS.md#thor-verification-17) or the [one of Milestone 7, update 1](docs/TESTS.md#thor-verification-15), where the battery and new crashes are still open, act on that first. For letters that look wrong, start with `GlyphFinder.cpp` (which letter goes where) and with `LetterPen.cpp` or `SoftPen.cpp` (how it looks). For the library, start with `ui/romlist/LibraryPanels.kt` (panels, pad, which game is chosen) and `LibraryMenu.kt` (content of the tabs). For the menu in a game, start with `ui/menu/TabbedMenu.kt` and `EmulatorMenu.kt`. For the screens on one panel, start with `impl/layout/OnePanel.kt` and `EmulatorActivity.arrange`. For a panel that stays black, a picture that stands still or a crash while the panels change, start with `EmulatorSurfaceView.kt` and `FrameRenderCoordinator.kt`. For the sides, start with `SideLines.cpp`. For things that the game leaves out, start with `wide3d.txt` and `Widescreen.kt`. For wrong shadows, start with `SunView.cpp` (where the sun stands, what throws a shadow) and `SceneLight.cpp` (what the picture gets). For going on after a game was left, start with `EmulatorViewModel.kt` and `FileSystemSaveStatesRepository.kt`.
4. **Use the owner's Thor for a short check before each release.** They allow it whenever it is plugged in. [DEVICE-TESTS.md](docs/DEVICE-TESTS.md) has their answers, the rules and the commands. Everything that resets settings and saves or makes the app crash stays in the simulator.

For reports on the sides of a game:
- **Still wrong somewhere:** ask for the place, a photo and, if possible, a copy of the save file. The owner's copies of five games are in `../my-games/`: Phantom Hourglass, Animal Crossing, Spirit Tracks, Mario Kart DS and Professor Layton. They are for the simulator and for the test app on the owner's own Thor, and must never go into Git, a release or any other place.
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
python -B tools/check_shaders.py
python -B tools/letters/test_letters.py emulator-5584
python -B tools/textures/test_textures.py emulator-5584
python -B tools/light/test_light.py emulator-5584
python -B tools/widescreen/test_widescreen.py
python -B tools/states/test_states.py
python -B tools/letters/scene_test.py emulator-5584
python -B tools/textures/scene_test.py emulator-5584
python -B tools/light/picture_test.py emulator-5584
python -B tools/widescreen/scene_test.py emulator-5584
python -B tools/menu/menu_test.py emulator-5584
python -B tools/menu/one_panel_test.py emulator-5584
python -B tools/menu/library_test.py emulator-5584
python -B tools/states/resume_test.py emulator-5584
python -B tools/states/resume_test.py emulator-5584 --beside
```

The Python lines need the simulator, except for `check_shaders.py`. The last nine also need the installed app and `adb shell "wm size 1920x1080; wm density 260"`, and they refuse to run on a real device. Run them one after the other, because they share the one display. `library_test.py` needs the nine scenes from `tools/panel-test/build.py` in Download/DS and nothing else there, and takes about 15 minutes. It also runs in parts, for example `cards pad`. The parts `stuck` and `endless` of `one_panel_test.py` use the debugger from `JAVA_HOME`.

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

Only when the owner asks. `gh` is not installed on this PC, so every release since part 3 of Milestone 3 was published with a git push and a [one-off GitHub Actions job](https://github.com/aquabender/dsEmuRemastered/actions/runs/52598883194):

1. Make a new Git repository outside this one with `core.autocrlf` set to false. Add the release files, SHA256.txt, notes.md and a workflow with `permissions: contents: write`.
2. Let the workflow run on pushes to a temporary branch such as `publish/m6-part-2`. It runs `sha256sum --check --strict SHA256.txt`, then `gh release create <tag> --repo "$GITHUB_REPOSITORY" --target <commit> --prerelease --title <title> --notes-file notes.md <files>` with `GH_TOKEN: ${{ github.token }}`.
3. Push only that branch. Read the files back from the public links, compare the hashes and delete the branch.

The inherited main.yaml runs on every push, and release.yaml on every new tag unless a GitHub Actions job made it. Both fail at "Setup Android SDK" in this repository. They do not affect the app or the releases.
