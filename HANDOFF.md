# Twinleaf DS · Milestone 4

## 1. What changed and why

Milestone 4 adds widescreen for commercial games. The owner had confirmed part 3 on the Thor first. All work is on `thor-dual-screen`, starting from 62dda8a3. The code is complete at 7b470fcb. Later commits only touch documents.

| Commit | Step |
| --- | --- |
| a7bd6504 | Prism Road, a homebrew scene that works like a commercial game |
| 579bdb09 | Native patch runner and picture measurement |
| 538c68d1 | Wide picture, profile field, Graphics button |
| e794371b | 337 converted patches for 124 games, and the converter |
| 7b470fcb | Correct label for games that only support 16:10 |

A DS game decides for itself how wide its camera is, so the emulator has to change the game's own numbers. There are two independent halves:

- **Numbers.** `assets/widescreen.txt` names a game version by game code and header checksum, and gives each address with its original, 16:10 and 16:9 value. At every vblank `renderer/Widescreen.cpp` checks the originals and writes the new values through the core's memory functions, so the JIT notices. If a value differs, nothing is written. Turning it off writes the originals back, and save states always hold the originals.
- **Shape.** `renderer/ViewShape.cpp` measures from the projection matrix and the viewport how wide each picture was drawn. The upper LCD follows that measurement and not the patch. That is why menus and film scenes show at 4:3 by themselves.

The owner chose to have the patches built into the app. They come from TWiLight Menu++ (GPL-3.0). `tools/widescreen/convert.py` converts them from a pinned commit and proves each one against its original.

## 2. Files

- **C/C++:** `app/src/main/cpp/renderer/Widescreen.h`, `Widescreen.cpp`, `ViewShape.cpp` (all new)
- **JNI:** `app/src/main/cpp/MelonDSAndroidJNI.cpp`, `MelonEmulator.kt`
- **CMake:** `app/CMakeLists.txt` builds `GPU3D.cpp` and `FrameQueue.cpp` from copies with three added lines, and stops if the text around them changes. No Gradle, SDK, dependency or submodule changes.
- **Kotlin:** `profiles/Widescreen.kt` (new), `GameProfile.kt`, `GraphicsChoice.kt`, `ProfileActivity.kt`, `ProfileStore.kt`, `domain/model/render/PresentFrameWrapper.kt`, `impl/layout/ThorPanels.kt`, `ui/emulator/DSRenderer.kt`, `EmulatorActivity.kt`, `EmulatorViewModel.kt`, `RuntimeLayoutView.kt`, `render/ExternalPresentation.kt`, `render/FrameRenderCallback.kt`, `render/FrameRenderCoordinator.kt`, `ui/romlist/LibraryPanels.kt`
- **Data:** `app/src/main/assets/widescreen.txt` (new, written by the converter, do not edit by hand)
- **Tests and tools:** `WidescreenTest.kt`, `HorizonTest.kt`, `tools/widescreen/*` (new), `tools/panel-test/road.c` (new), `prism.c`, `build.py`
- **Documents:** `docs/WIDESCREEN.md` (new), `docs/MILESTONE-4.md`, `docs/TESTS.md`, `docs/PROGRESS.md`, `docs/profiles/*`, `README.md`, `tools/panel-test/README.md`

`git diff --name-status 62dda8a3` lists them all.

## 3. Build status

Passing. JDK 21, Gradle 9.1, SDK and build tools 36, NDK 28.0.13004108, CMake 3.22.1. All three ABIs build. 48 JVM tests, eight instrumentation tests and 139 native checks passed. The [test report](docs/TESTS.md#milestone-4--widescreen-for-commercial-games) has the simulator results.

The local package is `../Milestone-4/`: Twinleaf-DS-debug.apk, Road.nds, START-HERE.txt, SHA256.txt and LICENSE. The APK has the same signer as before and installs over part 3. At the owner's request it was published on 2026-12-25 as the pre-release [twinleaf-m4-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m4-debug), tagged at 1e69bd98. Do not publish it again. Ask the owner before any other release.

- APK SHA-256 `2ed902f8010c00033bef2c9a1670a317de7035db38df5929cd5c7f3ad158fbc8`
- Road.nds SHA-256 `067f7d97f79fb32eb014ed2f02df5a7947ed71121884376c6ccd286248ff2bd4`

A change to road.c or the toolchain can move the patched numbers and change the header checksum. Copy the line that `build.py --road` prints to `OWN` in convert.py and run the converter again.

## 4. Known bugs and open points

- **No commercial game has been run, and nothing has been tested on the Thor.** The patches were made for the 3DS, and the 16:9 values are calculated.
- 2D and HUD on top of a wide picture are stretched. Things can appear late at the edges. 3D on the touch LCD stays 4:3 and can look narrow. Games that read the ratio once per scene change at their next scene.
- 37 published patches name no exact version, so they are left out: Mario Kart DS (Europe), Pokémon Diamond, Pearl, Platinum, HeartGold and SoulSilver (USA) and others. The brief asks for an exact match. The profile editor shows the version of a copy, so an exact line can be added when the owner reports one.
- 24 patches also swap the two screens, and 144 need code or pointers. All of them are left out. [The guide](docs/WIDESCREEN.md) lists what is supported.
- Animal Crossing: Wild World, Phantom Hourglass and Spirit Tracks have no published patch. New Super Mario Bros. needs a changed ROM.
- Input latency, heat and long sessions have not been measured on any build.
- HD packs: the app cannot save a game's textures yet, so a pack author needs them from somewhere else.

## 5. Exact next step

Wait for the owner's Thor report on the checks at the end of the [test report](docs/TESTS.md#milestone-4--widescreen-for-commercial-games), then act on it:

- **"No patch" with a version code:** look the game up in TWiLight Menu++ at the pinned commit. Add an exact line only if its original numbers are known. Never guess an address.
- **Picture stretched or narrow in one scene:** start with `ViewShape.cpp` and the scene's projection matrix, not with the patch.
- **"Waiting for the game" all the time:** the copy or the game's memory differs from the patch. Leave it at 4:3.

After that, the remaining Milestone 3 topics are texture capture for HD packs, model smoothing, lighting and frame interpolation.

To rebuild and test from the repository root in PowerShell:

```powershell
$env:JAVA_HOME = (Get-Item ../jdk-21*).FullName
$env:ANDROID_HOME = (Get-Item ../sdk).FullName
$env:GRADLE_USER_HOME = (Resolve-Path ../gradle-cache).Path
python tools/panel-test/build.py --road
.\gradlew.bat --max-workers=4 :app:assembleGitHubProdDebug :app:testGitHubProdDebugUnitTest :app:assembleGitHubProdDebugAndroidTest
python -B tools/widescreen/test_widescreen.py
```

The last line needs a running simulator or device.

## Notes

### Working with the simulator

- Start Twinleaf33 with `-gpu host`. With software GLES it only has ES 3.0, and OpenGL 3D and packs are off. Guest ANGLE crashes this image. The simulator has ES 3.1 and the Thor has ES 3.2.
- A build for one ABI (`-Pandroid.injected.build.abi=x86_64`) lands in `app/build/intermediates/apk/`, not in `outputs`, and needs `adb install -t`. Never ship that APK.
- `settings put global overlay_display_devices 800x600/180` adds a second display. Delete the setting afterwards.
- Debug builds have two launcher entries. Start the library with `am start -n io.github.aquabender.twinleaf.dev/me.magnum.melonds.ui.romlist.RomListActivity`.
- `input keyevent` is too short for the test scenes. Use `input keyevent --longpress`.

### Publishing a release

Only when the owner asks. `gh` is not installed on this PC, so part 3 and Milestone 4 were published with a git push and a [one-off GitHub Actions job](https://github.com/aquabender/dsEmuRemastered/actions/runs/51847329378):

1. Make a new Git repository outside this one with `core.autocrlf` set to false. Add the release files, SHA256.txt, notes.md and a workflow with `permissions: contents: write`.
2. Let the workflow run on pushes to a temporary branch such as `publish/m4`. It runs `sha256sum --check --strict SHA256.txt`, then `gh release create <tag> --repo "$GITHUB_REPOSITORY" --target <commit> --prerelease --title <title> --notes-file notes.md <files>` with `GH_TOKEN: ${{ github.token }}`.
3. Push only that branch. Read the files back from the public links, compare the hashes and delete the branch.

The inherited main.yaml runs on every push, and release.yaml on every new tag unless a GitHub Actions job made it. Both fail at "Setup Android SDK" in this repository. They do not affect the app or the releases.
