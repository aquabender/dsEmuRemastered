# Twinleaf DS · Milestone 8, part 2

## 1. What changed and why

The newest release is [twinleaf-m8-part-2-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-2-debug): [part 2](docs/MILESTONE-8.md#textures-tab) of Milestone 8, a Textures tab in the menu of a running game, with an export as an HD pack. It was tested in the simulator only. The owner asked for it on 2026-12-31, and their [five answers](docs/MILESTONE-8.md#the-owners-answers) say how it should be.

What part 2 brings:

- A list of every texture that the 3D scene has used since the start of the game. It works for every game with 3D graphics, as long as the graphics chip draws them.
- The tab **Textures**: small pictures of all of them, those on the screens first, and a larger look at one beside its version four times as large.
- **Save file** writes a zip that works as an HD pack at once: every texture four times as large, the originals beside them, `pack.json` and a short explanation. It goes on when the menu closes, it can be cancelled, and it stops at the size that the app can import.
- The menu of a game closes now when the home screen starts another one.
- The picture, the game, its saves and its states stay as they were.

The release before it is [twinleaf-m8-part-1-update-1-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-1-update-1-debug), smooth letters with thinner strokes. **The owner has not reported on any part of Milestone 8 from normal play yet, and their own app on the Thor may still have twinleaf-m7-update-1-debug.** With their yes to a release, it may be installed there over the cable when the Thor is plugged in, see [DEVICE-TESTS.md](docs/DEVICE-TESTS.md).

**A rule of the owner since 2026-12-29:** ask them five questions about what you are going to code before you start anything new, and start after the answers. The answers for Milestone 8 covered both parts, and both are built now.

## 2. Files

Changed since twinleaf-m8-part-1-update-1-debug (app code e86ddd37):

- **Gradle:** nothing.
- **CMake:** `app/CMakeLists.txt` (the two new files).
- **JNI:** new `app/src/main/cpp/SeenTexturesJNI.cpp` (gives the app the list, the pictures and the names). `app/src/main/cpp/MelonDSAndroidJNI.cpp` (a new game empties the list).
- **C/C++**, in `app/src/main/cpp/renderer/`: new `SeenTextures` (the list, without OpenGL). Changed: `TextureReplacer` (looks through the scene every third picture, and reads the texture memory only when it has to), `TexturePack` (`ShapeAttributes`, what belongs into a name) and `TextureFilter` (`Enlarge` with a chosen size). The core did not change.
- **Kotlin**, in `app/src/main/java/me/magnum/melonds/`: new `packs/SeenTextures.kt`, `packs/PackExport.kt` and `ui/emulator/TexturePage.kt`. Changed: `packs/PackStore.kt`, `ui/emulator/EmulatorMenu.kt`, `ui/emulator/EmulatorActivity.kt`, `ui/menu/GameMenu.kt`, `ui/menu/PageBuilder.kt`. New drawing: `res/drawable/menu_textures.xml`.
- **Tests and tools:** new `tools/textures/list_test.py`, `PackExportTest.kt`, and `PackExportStateTest.kt` (runs on a device). Changed: `tools/textures/texture_test.cpp`, `tools/textures/test_textures.py`, `tools/menu/menu_test.py`.

What part 1 and its update changed is in the [progress file](docs/PROGRESS.md).

## 3. Build status

Passing. It is built for all processor types from 73a38050, SHA-256 `8e996340b29b9fd4d3864e39bda86fd627665bc8912f1c9a25d0646d309ab767`. The local package is `../Milestone-8-part-2/`.

Every test passed on this file: 92 unit tests, 29 tests in the app, 52 shaders, the new `tools/textures/list_test.py` and the tests of all older milestones. With **Original**, every still picture is the same as in the published build. The [test report](docs/TESTS.md#milestone-8-part-2--textures-tab) has all numbers. Nothing of part 2 has run on the owner's Thor yet, because it was not connected.

## 4. Known bugs and open points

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

## 5. Exact next step

1. **Wait for the owner's report** on the [checks of part 2](docs/TESTS.md#thor-verification-18), and act on it first. If their Thor is plugged in, compare the speed there, this build against the release before it, with `tools/device/speed_test.py`.
2. **Go on with [Milestone 12](docs/MILESTONE-12.md), part 1:** the new look on every page, and the library like a 3DS. The owner answered ten questions about it on 2027-01-01, and that is the go-ahead. Show them pictures before a look is final. Milestones 9 to 11 come later, and each needs five questions first.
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

The Python lines need the simulator, except for `check_shaders.py`. The last ten also need the installed app and `adb shell "wm size 1920x1080; wm density 260"`, and they refuse to run on a real device. Run them one after the other, because they share the one display. `library_test.py` needs the nine scenes from `tools/panel-test/build.py` in Download/DS and nothing else there, and takes about 15 minutes. It also runs in parts, for example `cards pad`. The parts `stuck` and `endless` of `one_panel_test.py` use the debugger from `JAVA_HOME`.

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
