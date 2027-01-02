# Twinleaf DS · Milestone 8, part 3, after Milestone 12, part 2

## 1. What changed and why

**In work since 2027-01-02, built and not published: [Milestone 8, part 3](docs/MILESTONE-8.md#remastered-and-re-game).** The owner got a showcase of letters in a style they like and asked for it in the app, as a choice in **Graphics → Letters**. After five answers it became two choices: **Remastered** is as thick as the showcase, and **Re-Game** is as thick as the letters of each game. All letters of a font get one size and stand on the line of the game. The alphabet is our own drawing. 29 letters of the showcase were traced from somebody else's font, and none of them may come into this repository or a release. Original and Smooth are as before. The owner has a picture of all four looks from two of their games, and their opinion is open.

The newest release is [twinleaf-m12-part-2-update-1-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-2-update-1-debug): a clearer glass in the dark look, and no frozen library after sleep. Before it came [twinleaf-m12-part-2-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-2-debug), [part 2 of Milestone 12](docs/MILESTONE-12.md): a quick page, and save states with big pictures and names, and [twinleaf-m12-part-1-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-1-debug), part 1: a new look for all menus, and a library like a 3DS. All three were tested in the simulator only. The owner asked for ten questions about both on 2027-01-01, and their answers say how it should be. Nothing of Milestone 12 has run on their Thor yet.

**Update 1 of part 2** is published since 2027-01-02. The owner asked on 2027-01-02 why the dark look is not as see-through as the sketch that they had chosen. The picture of the game behind the menus was blurred about five times as much. Now it is like the sketch. It is in `ui/menu/Backdrop.kt` (`Glass`), and pictures of before and after went to the owner. The same build fixes a real fault of the published parts 1 and 2: after sleep, the library could freeze on the upper panel and take no keys (`Shelf.reveal` in `ui/romlist/Shelf.kt`).

What part 2 brings:

- The first tab of a running game begins with Resume, Quick save and Quick load as large buttons. Below them are Reset, Stop and the settings that the player has pinned. **X** on a setting, or a finger that stays on it, pins it or takes it away.
- The States tab has two big pictures in a row, and the newest state comes first. **New state** is always the first card. A state can have a name, in a game and in the library.
- Every new state has a second, sharp picture on the device. The files of the states did not change, so older builds can read them.
- Two faults are fixed. A state could keep the picture of the one before it when the menu closed at once, and that is older than this part. And a quick save that fails now says so on its button.

What part 1 brings:

- Two looks. **Soft** is light and has the color of the game at the top. **Glass** is dark and lies over a blurred picture of the game. The switch is **System → Dark look**. Every setting is a card of its own, and the letters are rounder (Nunito).
- The library has the games on the lower panel, as tiles with their last scene, and the chosen game big on the upper one. L1 or R1 opens its tabs, as before.
- When a game is left, the app copies one of its two screens, as sharp as it was drawn. That picture stays on the device.
- A page for all games behind **Settings** has everything that was in the bar at the top: order, dark look, new games, the menu of the DS or DSi, DSiWare and the settings of the app.
- The picture of a game, its saves and its states stay as they were. All functions of the old menus are still there.
- An older fault is fixed too. With the menu open, the picture behind it could keep its coarse textures or letters until the game went on.

The release before it is [twinleaf-m8-part-2-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-2-debug), the Textures tab of Milestone 8. **The owner has not reported on any part of Milestone 8 from normal play yet, and their own app on the Thor may still have twinleaf-m7-update-1-debug.** With their yes to a release, it may be installed there over the cable when the Thor is plugged in, see [DEVICE-TESTS.md](docs/DEVICE-TESTS.md).

**A rule of the owner since 2026-12-29:** ask them five questions about what you are going to code before you start anything new, and start after the answers. The ten answers of 2027-01-01 cover all three parts of Milestone 12, in their order. Each part is a release of its own and needs its own yes.

## 2. Files

Milestone 8, part 3 (commits 445a2161, a09296ab and ec79801d):

- **C/C++**, in `app/src/main/cpp/`: new `renderer/Alphabet.cpp`, `renderer/Alphabet.h` and `renderer/Alphabet.inc`, which `tools/letters/alphabet.py` writes. Changed: `renderer/GameLetters`, `renderer/TypefacePen`, `renderer/ScreenLetters` and `renderer/SmoothLetters`.
- **JNI:** one line in `MelonDSAndroidJNI.cpp`, which passes the number of the look on.
- **Gradle/CMake:** `app/CMakeLists.txt` lists the new file.
- **Kotlin:** `profiles/GameProfile.kt` (numbers 2 and 3), `ui/menu/GameMenu.kt`, `ui/emulator/EmulatorActivity.kt`, `ui/emulator/EmulatorViewModel.kt`, `MelonEmulator.kt` (a comment).
- **Tests:** `GraphicsChoiceTest.kt`, `tools/letters/letter_test.cpp`, `tools/letters/test_letters.py`, `tools/letters/scene_test.py`. Also `docs/profiles/schema.json`.

Milestone 12, part 2, and its update 1:

Changed since twinleaf-m12-part-1-debug (app code 15044b89):

- **Gradle, CMake, JNI, C/C++:** nothing.
- **Kotlin**, in `app/src/main/java/me/magnum/melonds/`:
  - Quick page and pins: new `ui/menu/Pins.kt`, `ui/emulator/EmulatorMenu.kt`, `ui/menu/PageBuilder.kt`, `TabbedMenu.kt`, `MenuCursor.kt`, `MenuControls.kt`, `GameCard.kt`.
  - States: new `ui/menu/BigCards.kt`, `ui/menu/GameMenu.kt`, `GameData.kt`, `ui/romlist/LibraryMenu.kt`, `domain/model/SaveStateSlot.kt`, `domain/repositories/SaveStatesRepository.kt`, `impl/FileSystemSaveStatesRepository.kt`, `impl/SaveStateScreenshotProvider.kt`, `impl/SceneStore.kt`, `ui/emulator/EmulatorViewModel.kt`.
- **Resources:** new `drawable/menu_pin.xml`, `menu_edit.xml`, `menu_add.xml`, `menu_save.xml`, `menu_load.xml`.
- **Tests and tools:** new `AgeTest.kt`. Changed: `tools/menu/menu_test.py`, `tools/menu/library_test.py`, `tools/menu/one_panel_test.py`.

What part 1 changed since twinleaf-m8-part-2-debug (app code 73a38050):

- **Gradle, CMake:** nothing. The core did not change.
- **JNI and C/C++**, only for the older fault, in `app/src/main/cpp/`: `MelonDSAndroidJNI.cpp`, `renderer/SmoothLetters.cpp`, `renderer/SmoothLetters.h`, `renderer/ScreenLetters.cpp`. The Kotlin side of it is in `MelonEmulator.kt` and `EmulatorViewModel.kt`.
- **Kotlin**, in `app/src/main/java/me/magnum/melonds/`:
  - New look: `profiles/TwinUi.kt`, new `profiles/GameColor.kt`, new `ui/menu/Backdrop.kt`, `ui/menu/MenuFrame.kt`, `MenuControls.kt`, `PageBuilder.kt`, `GameCard.kt`, `GameMenu.kt`, `TabbedMenu.kt`, new `PadSteps.kt`.
  - Library, in `ui/romlist/`: new `Shelf.kt`, `Hero.kt`, `GameTile.kt`. Changed: `LibraryPanels.kt`, `LibraryMenu.kt`, `LibraryFragment.kt`, `RomListActivity.kt`, `RomListViewModel.kt`, `NoRomSearchDirectoriesFragment.kt`. Gone: `LibraryCards.kt`, `LibraryGrid.kt`.
  - Last scene: new `ui/emulator/render/SceneCamera.kt` and `impl/SceneStore.kt`. Changed: `FrameRenderCoordinator.kt`, `GlContext.kt`, `EmulatorActivity.kt`, `EmulatorViewModel.kt`, `EmulatorMenu.kt`, `ui/menu/GameData.kt`, `impl/SaveStateScreenshotProvider.kt`. `ExternalPresentation.kt` only gives the bar of a panel the color of the menu.
- **Resources:** new `assets/fonts/nunito.ttf` with its license. `layout/activity_rom_list.xml` is only a frame now. Gone: `layout/library_fragment.xml`, `menu/rom_list_menu.xml`.
- **Tests and tools:** new `LookTest.kt`, `tools/menu/library_test.py` rewritten. Changed: `tools/menu/menu_test.py`, `tools/menu/one_panel_test.py`, `tools/textures/list_test.py`, `tools/textures/scene_test.py`.

What the parts before it changed is in the [progress file](docs/PROGRESS.md).

## 3. Build status

**Milestone 8, part 3 builds without errors** (a09296ab, debug, for the processor type of the simulator). The unit tests, all eleven parts of `tools/letters/test_letters.py` and 97 of 97 checks of `tools/letters/scene_test.py` passed. **Not run yet with this code:** the build for all processor types, `test_letters.py --checked`, and every other test of the project. What follows is about the newest release.

Passing. The newest build is update 1 of part 2, from 60da74a5 for all processor types, SHA-256 `d05b6d8265c4ccfc5f4f28500ae7f11e4f0426a97937cea67c6988e32a145ff9`. Its tests are in the [test report](docs/TESTS.md#milestone-12-part-2-update-1--a-clearer-glass).

The published part 2 is built for all processor types from 5b4292d5, SHA-256 `896689c904f43308330faa05a4860d1cb39578e453fdba0ad1e38f0b06b4d859`. The local package is `../Milestone-12-part-2/`.

Every test passed on this file. The [test report](docs/TESTS.md#milestone-12-part-2--the-quick-page-and-states-with-pictures-and-names) has all numbers. Nothing of it has run on the owner's Thor yet, because it was not connected.

## 4. Known bugs and open points

- **Remastered and Re-Game:** nothing of it has run on the Thor. Where a font of a game draws a letter without its accent, such as ü in the small font of Animal Crossing, ours gets small. Signs that the alphabet does not have look the same as with Smooth.

- **The published parts 1 and 2 of Milestone 12 can freeze after sleep.** In the library on two panels, the upper one stays as it is then and takes no keys until the app is closed. Update 1 of part 2 fixes it.
- **The quick page and the states:** not seen on the Thor yet. A state of an older build has a coarse picture until somebody saves over it. Names and sharp pictures are only on this device, so they do not come along with a copied state. The quick page was not tried in hardcore mode. What the second picture costs during a quick save by a button, while the game goes on, was not measured. A new state takes the first free place, and nobody can choose the place any more.
- **The new look and the library:** not seen on the Thor yet. A game that was played before this build shows the picture of its newest state until it is left once more, and that picture is only as sharp as a DS. Android 7 has its own letters in the menus. The screens for all settings, the buttons, the cheat list and the questions are still Android's.
- **Textures tab:** it only has textures of the 3D scene, only while the graphics chip draws it, and only what the game has shown since its start. Texts and figures that a game draws as small 3D pieces are in the list too. A texture whose colors change is there once for every set of colors. Films are left out. See the [list](docs/MILESTONE-8.md#textures-tab). What it costs on the Thor is not known. In the simulator, the difference was too small to measure.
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
- The timing was measured in the simulator and says nothing about the Thor. Input latency, heat and long sessions have not been measured on any build.
- From Milestone 4: 37 published patches name no exact version and are left out. Wide 3D is the way for those games now.

## 5. Exact next step

**First finish Milestone 8, part 3:**

1. Hear what the owner says about the picture of the four looks (sent on 2027-01-02, private because it is from their games). Change size or thickness in `Alphabet::Fit` if they want that.
2. Build for all processor types, run `tools/letters/test_letters.py --checked` and all other tests from the [list of the last release](docs/TESTS.md#milestone-12-part-2-update-1--a-clearer-glass), and write the results into the [test report](docs/TESTS.md#milestone-8-part-3--remastered-and-re-game).
3. Publish it as `twinleaf-m8-part-3-debug` after their yes. They have not given it. The five checks for the Thor are in the test report.

Then comes what was planned before:

1. **The owner's report comes first**, on the checks of [part 1](docs/TESTS.md#thor-verification-19), [part 2](docs/TESTS.md#thor-verification-20) and its [update 1](docs/TESTS.md#thor-verification-21). If their Thor is plugged in, look at the library, a last scene, the quick page and the question for a name there with the test app. They have said yes to all three releases, so the newest one may be installed in their own app too, while that one is not running.
2. **Then part 3 of [Milestone 12](docs/MILESTONE-12.md):** a short loading screen on both panels with the icon, name and color of the game, movement in the menus, and soft sounds that the **Sound** tab can switch off. The ten answers cover it. The sounds have to be made for this project, and a game never waits for an animation.
3. If the owner reports from the Thor on the [list of checks](docs/TESTS.md#thor-verification-17) or the [one of Milestone 7, update 1](docs/TESTS.md#thor-verification-15), where the battery and new crashes are still open, act on that first. For letters that look wrong, start with `GlyphFinder.cpp` (which letter goes where) and with `LetterPen.cpp` or `SoftPen.cpp` (how it looks). For the Textures tab, start with `TextureReplacer::Look` (what gets into the list), `TexturePage.kt` (the tab) and `PackExport.kt` (the file). For the library, start with `ui/romlist/LibraryPanels.kt` (panels, pad, which game is chosen) and `LibraryMenu.kt` (content of the tabs). For the menu in a game, start with `ui/menu/TabbedMenu.kt` and `EmulatorMenu.kt`. For the screens on one panel, start with `impl/layout/OnePanel.kt` and `EmulatorActivity.arrange`. For a panel that stays black, a picture that stands still or a crash while the panels change, start with `EmulatorSurfaceView.kt` and `FrameRenderCoordinator.kt`. For the sides, start with `SideLines.cpp`. For things that the game leaves out, start with `wide3d.txt` and `Widescreen.kt`. For wrong shadows, start with `SunView.cpp` (where the sun stands, what throws a shadow) and `SceneLight.cpp` (what the picture gets). For going on after a game was left, start with `EmulatorViewModel.kt` and `FileSystemSaveStatesRepository.kt`.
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
python -B tools/textures/list_test.py emulator-5584
python -B tools/light/picture_test.py emulator-5584
python -B tools/widescreen/scene_test.py emulator-5584
python -B tools/menu/menu_test.py emulator-5584
python -B tools/menu/one_panel_test.py emulator-5584
python -B tools/menu/library_test.py emulator-5584
python -B tools/states/resume_test.py emulator-5584
python -B tools/states/resume_test.py emulator-5584 --beside
```

The Python lines need the simulator, except for `check_shaders.py`. The last ten also need the installed app and `adb shell "wm size 1920x1080; wm density 260"`, and they refuse to run on a real device. Run them one after the other, because they share the one display. `library_test.py` needs the nine scenes from `tools/panel-test/build.py` in Download/DS and nothing else there, and takes about 15 minutes. It also runs in parts, for example `tiles pad`. The parts `stuck` and `endless` of `one_panel_test.py` use the debugger from `JAVA_HOME`.

## Notes

### Working with the simulator

- **If the simulator freezes or ends with code 5,** an overlay program such as RivaTuner Statistics Server is running on the PC and has put its DLL into it. `python -B tools/start_simulator.py` starts the simulator without such hooks. The other program can stay open.
- The script leaves the virtual device as it is, so every start begins with an old build of the app and a second display of 800x600. Install the current APK, push the scenes and run `settings delete global overlay_display_devices` first. If many checks fail at once, see whether the right build is installed.
- Start Twinleaf33 with `-gpu host`. With software GLES it only has ES 3.0, and OpenGL 3D and packs are off. Guest ANGLE crashes this image. The simulator has ES 3.1 and the Thor has ES 3.2.
- A build for one ABI (`-Pandroid.injected.build.abi=x86_64`) lands in `app/build/intermediates/apk/`, not in `outputs`, and needs `adb install -t`. Never ship that APK.
- `settings put global overlay_display_devices 800x600/180` adds a second display. Delete the setting afterwards. The app remembers its lower display by name and size, so assign a display of another size again with **Assign displays**. Use 1240x1080/320 and `wm size 1920x1080` for the panels of the Thor.
- For a second screen exactly like the lower one of the Thor, run `adb -s emulator-5584 emu multidisplay add 1 1240 1080 369 1035` and assign `Emulator 2D Display|false|1240x1080` as the lower panel. `adb -s emulator-5584 emu screenrecord screenshot --display 1 <folder>` takes a picture of it, in full size and not see-through. `multidisplay del 1` removes it again, and the tests need that.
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
