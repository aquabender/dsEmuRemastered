# Twinleaf DS · Milestone 5, update 1

## 1. What changed and why

Milestone 5 shows more of the 3D world on the left and right in any DS game, without a patch. After installing it, the owner reported on 2026-12-26 that the sides are wrong on land in Phantom Hourglass, and that the game is fine with widescreen off. Update 1 fixes the faults that showed up with the owner's own copy in the simulator. All work is on `thor-dual-screen`. The app's code is complete at 8a7058aa. Later commits only touch the test scene and documents.

| Commit | What it does |
| --- | --- |
| 65e669a1 | Sprites, film scenes, text boxes, circles and story pages |
| 216c84a3, c67606f5 | A circle that touches only one border. The first of the two contains a test recorder by mistake and does not build |
| 1cd3baee | The map that slides over the world |
| 8a7058aa, abe10a44 | The same situations in Prism Isle, `scene_test.py`, checks for every texture format, guide |

- **Sprites.** `WideGeometry::HasPerspective` looks at the projection matrix too. A sprite that faces the camera has no perspective in its own matrix, so it was cut like a health bar.
- **Where the view ends.** A flat 3D picture at a border of the LCD has nothing more to show beside it. `WideView.cpp` decides at the end of a frame: a picture behind the world or one that can be seen through goes on like in a mirror. All others count as covers. If covers hide at least 128 of the 192 lines of a border, that side ends there (`WideGeometry::EndsOf`).
- **2D layers.** `SideLines.cpp` looks past up to four pixels that a window hides at a border, or that are empty beside a torn edge. A see-through layer that ends before the border on most of its lines is a box and ends on the LCD.
- **How Milestone 5 works** is described in [docs/WIDESCREEN.md](docs/WIDESCREEN.md#how-it-works) and [docs/PROGRESS.md](docs/PROGRESS.md).

## 2. Files

- **C/C++:** `app/src/main/cpp/renderer/`: `WideGeometry`, `WideView`, `SideLines`, `SideCompositor` (.cpp and .h each)
- **CMake:** `app/CMakeLists.txt`, two lines that go into the generated copy of `GPU3D.cpp`
- **JNI, Kotlin, Gradle, submodule:** no changes since Milestone 5
- **Tests and tools:** `tools/widescreen/wideview_test.cpp`, `tools/widescreen/scene_test.py` (new), `tools/panel-test/isle.c`
- **Documents:** `README.md`, `docs/MILESTONE-5.md`, `docs/WIDESCREEN.md`, `docs/TESTS.md`, `docs/PROGRESS.md`, `docs/avd/isle-sides.jpg` (new), `tools/panel-test/README.md`

`git diff --name-status 1de77637` lists all changes since the published build.

## 3. Build status

Passing. JDK 21, Gradle 9.1, SDK and build tools 36, NDK 28.0.13004108, CMake 3.22.1. All three ABIs build. 53 JVM tests, eight instrumentation tests, 25,682 native checks and the ten checks of the scene passed. The [test report](docs/TESTS.md#milestone-5-update-1--phantom-hourglass) has the simulator results.

The local package is `../Milestone-5-update-1/`: Twinleaf-DS-debug.apk, Isle.nds, START-HERE.txt, SHA256.txt and LICENSE. The APK has the same signer as before and installs over Milestone 5. The owner approved it, and it is published as [twinleaf-m5-update-1-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-update-1-debug). The first version stays published as [twinleaf-m5-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-debug). Do not overwrite either of them, and ask the owner before any other release.

- APK SHA-256 `3cda65e0220181287f120c139a9ec2d8239d3158a37b50ac0a586fde1b589eba`
- Isle.nds SHA-256 `54ed72116db84e67817410626bd1015ac196ea838ccd1d13b4f9c2d61d98f75c`

## 4. Known bugs and open points

- **The fixes have not been confirmed on the Thor.** In Phantom Hourglass only the part from the beginning to the mountain cave has been seen. The Temple of the Ocean King, the sea and everything later are open. No other commercial game has been run, and Milestone 4 has no report yet.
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

The owner wants a new menu and more features, after a video. [docs/MILESTONE-6.md](docs/MILESTONE-6.md) has the plan, and step 1 comes next. If the owner reports on the checks at the end of the [test report](docs/TESTS.md#milestone-5-update-1--phantom-hourglass), act on that first:
- **Still wrong somewhere in Phantom Hourglass:** ask for the place, a photo and, if possible, a copy of the save file. The owner's copy of the game is in `../my-games/`. It is for the simulator only and must never go into Git, a release or any service.
- **Things missing at the sides:** ask whether they appear late or never. The game leaves them out, so look for its camera number in the owner's own copy. Never guess an address.
- **Flicker, or a menu that stays wide:** start with `SideLines.cpp` and the registers of that scene.
- **Too slow:** compare 3D resolutions first. The app draws a third more.
- **Widescreen in a patched game is wrong:** see the notes for Milestone 4 in `docs/PROGRESS.md`.

To rebuild and test from the repository root in PowerShell:

```powershell
$env:JAVA_HOME = (Get-Item ../jdk-21*).FullName
$env:ANDROID_HOME = (Get-Item ../sdk).FullName
$env:GRADLE_USER_HOME = (Resolve-Path ../gradle-cache).Path
python tools/panel-test/build.py --isle
.\gradlew.bat --max-workers=4 :app:assembleGitHubProdDebug :app:testGitHubProdDebugUnitTest :app:assembleGitHubProdDebugAndroidTest
python -B tools/widescreen/test_widescreen.py
python -B tools/widescreen/scene_test.py emulator-5584
```

The last two lines need the simulator. `scene_test.py` also needs the installed app and `adb shell wm size 1920x1080`, and it refuses to run on a real device.

## Notes

### Working with the simulator

- Start Twinleaf33 with `-gpu host`. With software GLES it only has ES 3.0, and OpenGL 3D and packs are off. Guest ANGLE crashes this image. The simulator has ES 3.1 and the Thor has ES 3.2.
- A build for one ABI (`-Pandroid.injected.build.abi=x86_64`) lands in `app/build/intermediates/apk/`, not in `outputs`, and needs `adb install -t`. Never ship that APK.
- `settings put global overlay_display_devices 800x600/180` adds a second display. Delete the setting afterwards. The app remembers its lower display by name and size, so assign a display of another size again with **Assign displays**. Use 1240x1080/320 and `wm size 1920x1080` for the panels of the Thor.
- Debug builds have two launcher entries. Start the library with `am start -n io.github.aquabender.twinleaf.dev/me.magnum.melonds.ui.romlist.RomListActivity`.
- `input keyevent` is too short for the test scenes. Use `input keyevent --longpress`.
- `connectedAndroidTest` needs files that are not in the offline Gradle cache. Install both APKs and run `adb shell am instrument -w io.github.aquabender.twinleaf.dev.test/androidx.test.runner.AndroidJUnitRunner` instead.

### Publishing a release

Only when the owner asks. `gh` is not installed on this PC, so part 3, Milestone 4, Milestone 5 and its update 1 were published with a git push and a [one-off GitHub Actions job](https://github.com/aquabender/dsEmuRemastered/actions/runs/51889077199):

1. Make a new Git repository outside this one with `core.autocrlf` set to false. Add the release files, SHA256.txt, notes.md and a workflow with `permissions: contents: write`.
2. Let the workflow run on pushes to a temporary branch such as `publish/m5`. It runs `sha256sum --check --strict SHA256.txt`, then `gh release create <tag> --repo "$GITHUB_REPOSITORY" --target <commit> --prerelease --title <title> --notes-file notes.md <files>` with `GH_TOKEN: ${{ github.token }}`.
3. Push only that branch. Read the files back from the public links, compare the hashes and delete the branch.

The inherited main.yaml runs on every push, and release.yaml on every new tag unless a GitHub Actions job made it. Both fail at "Setup Android SDK" in this repository. They do not affect the app or the releases.
