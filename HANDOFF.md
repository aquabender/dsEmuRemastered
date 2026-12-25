# Twinleaf DS · Milestone 5

## 1. What changed and why

Milestone 5 shows more of the 3D world on the left and right in any DS game, without a patch. The owner asked for it because games such as The Legend of Zelda: Phantom Hourglass have no published patch, and approved the plan on 2026-12-25. All work is on `thor-dual-screen`, starting from 99ad586b. The app's code is complete at bd642357. Later commits only touch the test scene and documents.

| Commit | Step |
| --- | --- |
| 9ce45090 | Plan and checks |
| 6318954a, 6f4ef402, 1de77637 | Prism Isle, a homebrew scene that is played on the touch LCD |
| 63556e49 | Wide 3D: renderer, JNI, profile field, Graphics button, touch |
| 926548a1, bd642357 | Guide, finer checks, texts for special cases |

A DS game sends more of its world than fits on the LCD, and the hardware cuts off the rest. The app now moves that cut outwards and draws 342 instead of 256 pixels. The game gets back only the middle.

- **Cut.** `WideGeometry.cpp` squeezes X before the cut and undoes it afterwards. The idea comes from [WideMelon](https://github.com/pruefsumme/widemelon) (GPL-3.0-or-later). A flat 3D picture as wide as the LCD, like a sky or a fade, is stretched to the new edges.
- **State.** `WideView.cpp` connects this to the core. Polygons beside the LCD use the memory that the LCD leaves over and cost the game no time.
- **Frame.** `SideCompositor.cpp` draws a frame with sides. Fades, tints, brightness and windows of the 2D engine go on beside the LCD. With 3D on both LCDs, the sides of each picture are kept for the frame in between. `SideLines.cpp` closes the sides in menus.
- **Display.** `DSRenderer.kt` leaves both LCDs where they are and lets the picture go on beside them where the panel has room. The Thor's lower panel has none, so a game on the touch LCD needs R3 or Touch Focus.
- **Setting.** The profile field `widescreen` has the new value 3, Wide 3D. It is off by default, in Original, in hardcore mode and together with the Horizon camera. It needs OpenGL ES 3.1.
- **Older fault fixed.** Settings that reached the core during its first frame were lost, so a game could start at 1× without its profile. `MelonDSAndroidJNI.cpp` now applies them on the emulator thread before a frame.

## 2. Files

- **C/C++:** new in `app/src/main/cpp/renderer/`: `WideGeometry`, `SideLines`, `WideView`, `SideCompositor` (.cpp and .h each). Changed: `GPU3D_OpenGL.cpp`, `GPU_OpenGL.cpp`, `PackCompositor.cpp`, `PackCompositor.h`
- **JNI:** `app/src/main/cpp/MelonDSAndroidJNI.cpp`, `MelonEmulator.kt`
- **CMake:** `app/CMakeLists.txt` adds lines to generated copies of `GPU3D.cpp`, `FrameQueue.cpp` and `ScreenshotRenderer.cpp`, and stops if the text around them changes. No Gradle, SDK, dependency or submodule changes.
- **Kotlin:** `common/opengl/ShaderProgramSource.kt`, `domain/model/render/PresentFrameWrapper.kt`, `impl/layout/ThorPanels.kt`, `profiles/GameProfile.kt`, `GraphicsChoice.kt`, `ProfileActivity.kt`, `Widescreen.kt`, `ui/emulator/DSRenderer.kt`, `EmulatorActivity.kt`, `EmulatorViewModel.kt`, `RuntimeLayoutView.kt`, `input/Stylus.kt`, `input/TouchscreenInputHandler.kt`, `render/ExternalPresentation.kt`, `render/FrameRenderCallback.kt`, `render/FrameRenderCoordinator.kt`
- **Tests and tools:** `ThorTest.kt`, `WidescreenTest.kt`, `tools/widescreen/wideview_test.cpp` (new), `test_widescreen.py`, `tools/panel-test/isle.c` and `shapes.h` (new), `prism.c`, `road.c`, `build.py`
- **Documents:** `README.md`, `docs/MILESTONE-5.md` (new), `docs/WIDESCREEN.md`, `docs/TESTS.md`, `docs/PROGRESS.md`, `docs/profiles/*`, `docs/avd/isle-compare.jpg` (new), `tools/panel-test/README.md`, `.gitignore`

`git diff --name-status 99ad586b` lists them all.

## 3. Build status

Passing. JDK 21, Gradle 9.1, SDK and build tools 36, NDK 28.0.13004108, CMake 3.22.1. All three ABIs build. 53 JVM tests, eight instrumentation tests and 24,933 native checks passed. The [test report](docs/TESTS.md#milestone-5--widescreen-without-a-patch) has the simulator results.

The local package is `../Milestone-5/`: Twinleaf-DS-debug.apk, Isle.nds, START-HERE.txt, SHA256.txt and LICENSE. The APK has the same signer as before and installs over Milestone 4. At the owner's request it was published on 2026-12-25 as the pre-release [twinleaf-m5-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-debug), tagged at b21ecab7. Do not publish it again. Ask the owner before any other release.

- APK SHA-256 `857497d811156787cc3071a5d1f80312bc772ced6c99f024111b2ad96c574474`
- Isle.nds SHA-256 `058aa59712cbd39a933f8202d15fb37c970d2c58d798fa09584a710ecefab8f9`

## 4. Known bugs and open points

- **No commercial game has been run, and nothing of Milestones 4 and 5 has been confirmed on the Thor.**
- A game that leaves out what lies beside the LCD has gaps there, or things appear late. The app cannot see that from the outside.
- 3D surfaces that cross the old border are shaded slightly differently in the middle, because they are now cut further out. The report has the numbers.
- A sky made of several flat pieces is not stretched. A game that only shows a stored copy of its 3D picture stays 4:3. A game that draws two halves of one scene in alternate frames could flicker at the sides. No test covers that.
- The hardware's box test also uses the wider cut, so a game that asks it can send more than on a DS. Its polygon and corner counters include the sides.
- The timing was measured in the simulator while other programs used the PC. It shows no slowdown against Milestone 4, but says nothing about the Thor. Input latency, heat and long sessions have not been measured on any build.
- From Milestone 4: 37 published patches name no exact version and are left out, among them Mario Kart DS (Europe) and several Pokémon games. Wide 3D is the way for those games now.
- HD packs: the app cannot save a game's textures yet, so a pack author needs them from somewhere else.

## 5. Exact next step

Wait for the owner's Thor report on the checks at the end of the [test report](docs/TESTS.md#milestone-5--widescreen-without-a-patch), then act on it:
- **Things missing at the sides in one game:** ask whether they appear late or never. The game leaves them out, so look for its camera number in the owner's own copy. 121 of the 124 patched games use `1555`. Never guess an address.
- **Flicker, or a menu that stays wide:** start with `SideLines.cpp` and the registers of that scene.
- **Too slow:** compare 3D resolutions first. The app draws a third more.
- **Widescreen in a patched game is wrong:** see the notes for Milestone 4 in `docs/PROGRESS.md`.

After that, the remaining Milestone 3 topics are texture capture for HD packs, model smoothing, lighting and frame interpolation.

To rebuild and test from the repository root in PowerShell:

```powershell
$env:JAVA_HOME = (Get-Item ../jdk-21*).FullName
$env:ANDROID_HOME = (Get-Item ../sdk).FullName
$env:GRADLE_USER_HOME = (Resolve-Path ../gradle-cache).Path
python tools/panel-test/build.py --isle
.\gradlew.bat --max-workers=4 :app:assembleGitHubProdDebug :app:testGitHubProdDebugUnitTest :app:assembleGitHubProdDebugAndroidTest
python -B tools/widescreen/test_widescreen.py
```

The last line needs a running simulator or device.

## Notes

### Working with the simulator

- Start Twinleaf33 with `-gpu host`. With software GLES it only has ES 3.0, and OpenGL 3D and packs are off. Guest ANGLE crashes this image. The simulator has ES 3.1 and the Thor has ES 3.2.
- A build for one ABI (`-Pandroid.injected.build.abi=x86_64`) lands in `app/build/intermediates/apk/`, not in `outputs`, and needs `adb install -t`. Never ship that APK.
- `settings put global overlay_display_devices 800x600/180` adds a second display. Delete the setting afterwards. The app remembers its lower display by name and size, so assign a display of another size again with **Assign displays**. Use 1240x1080/320 and `wm size 1920x1080` for the panels of the Thor.
- Debug builds have two launcher entries. Start the library with `am start -n io.github.aquabender.twinleaf.dev/me.magnum.melonds.ui.romlist.RomListActivity`.
- `input keyevent` is too short for the test scenes. Use `input keyevent --longpress`.

### Publishing a release

Only when the owner asks. `gh` is not installed on this PC, so part 3, Milestone 4 and Milestone 5 were published with a git push and a [one-off GitHub Actions job](https://github.com/aquabender/dsEmuRemastered/actions/runs/51847329378):

1. Make a new Git repository outside this one with `core.autocrlf` set to false. Add the release files, SHA256.txt, notes.md and a workflow with `permissions: contents: write`.
2. Let the workflow run on pushes to a temporary branch such as `publish/m5`. It runs `sha256sum --check --strict SHA256.txt`, then `gh release create <tag> --repo "$GITHUB_REPOSITORY" --target <commit> --prerelease --title <title> --notes-file notes.md <files>` with `GH_TOKEN: ${{ github.token }}`.
3. Push only that branch. Read the files back from the public links, compare the hashes and delete the branch.

The inherited main.yaml runs on every push, and release.yaml on every new tag unless a GitHub Actions job made it. Both fail at "Setup Android SDK" in this repository. They do not affect the app or the releases.
