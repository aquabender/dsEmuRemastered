# Twinleaf DS · Milestone 3 part 3

## What changed and why

Part 3 adds HD packs: a user-supplied zip that replaces a game's textures and bitmap letters while it runs. The owner had confirmed part 2 on the Thor first. All work is on `thor-dual-screen`, starting from e304b170. The code is complete at f6a27eeb. Later commits only touch documents.

| Commit | Step |
| --- | --- |
| 578c5593 | Prism Gallery, a textured homebrew scene, and the tool that builds its pack |
| 2a39cfaf | OpenGL renderer built from project copies, now also on ES 3.1 |
| 4bf718b3 | Textures replaced by content and palette |
| 9add0137 | Pack import, choice and removal |
| f6a27eeb | Redrawn letters, and full color depth for 3D with a pack |

How it works:

- **Renderer copies.** CMake removes GPU3D_OpenGL.cpp and GPU_OpenGL.cpp from the core and builds the copies in `app/src/main/cpp/renderer/`. The submodule stays untouched at 654270ec. When the core is updated, compare the copies with the new originals. Each starts with a note on what it adds.
- **Textures.** TextureReplacer hashes texels and used palette colors, asks the pack for an image and marks the polygon. The patched fragment shader then samples the image instead. Without a pack the core's own shaders run.
- **Letters.** GlyphFinder searches the finished 2D picture for the pack's glyphs and paints them over. PackCompositor draws the HD letters on top in the same color. It only searches again when a picture changes.
- **Packs.** PackStore checks a zip completely and then installs it to `files/packs/<game sha256>/<pack id>`. ActivePack decodes images on two loader threads. TexturePack passes them to the emulation thread. Original mode bypasses all of it.

## Files

- Native: `app/src/main/cpp/renderer/*`, `app/src/main/cpp/PackJNI.cpp`, `app/CMakeLists.txt`
- Kotlin: `packs/PackManifest.kt`, `packs/PackStore.kt`, `packs/ActivePack.kt`, and changes in `profiles/GraphicsChoice.kt`, `profiles/ProfileActivity.kt`, `ui/emulator/EmulatorActivity.kt`, `EmulatorViewModel.kt`, `QuickMenu.kt`, `ToastEvent.kt`, `VideoPreferencesFragment.kt`
- Tests: `app/src/test/java/me/magnum/melonds/PackStoreTest.kt`, `tools/packs/glyph_test.cpp`, `tools/packs/test_glyphs.py`
- Scene and tools: `tools/panel-test/gallery*.*`, `tools/panel-test/build.py`, `tools/packs/twinpack.py`
- Documents: `docs/packs/README.md`, `docs/profiles/gallery.json`, `docs/avd/gallery-*`, and updates to the other guides

`git diff --name-status e304b170` lists them all. No dependency, SDK, Gradle or submodule changes.

## Build and verification

JDK 21, Gradle 9.1, SDK and build tools 36, NDK 28.0.13004108, CMake 3.22.1. All three ABIs build. 41 JVM tests and eight instrumentation tests passed, along with the letter tests and an offline shader check for ES 3.1 and 3.2. The [test report](docs/TESTS.md#milestone-3-part-3--hd-packs) has the simulator results.

The local bundle is `../Milestone-3-Part-3/`: Twinleaf-DS-debug.apk, Gallery.nds, prism-gallery-hd.zip, gallery.json, START-HERE.txt, SHA256.txt and LICENSE. The APK has the same signer as part 2. At the owner's request it was published on 2026-12-25 as the pre-release [twinleaf-m3-part3-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m3-part3-debug), tagged at ef7b6d8c. Do not publish it again. Ask the owner before any other release.

- APK SHA-256 `841f92e3dee3a03df54bb35b0ad780a7246b0b477114ddb464e58a5058b69303`
- Gallery.nds SHA-256 `88ef3ddfafaa9f712cd08cdded291f63f3acd1383e26b7bbfb5a030c51fdf208`
- prism-gallery-hd.zip SHA-256 `beff4709d5b40a8fb51c9287eb8fe0f23c10175c3b04011fc08d643562536351`

A change to gallery.c, gallery.bin or the toolchain changes the ROM's digest. Rebuild the pack and gallery.json with it.

## Known limitations

- Nothing in part 3 has run on the Thor yet. The simulator has ES 3.1 and the Thor has ES 3.2, which uses the shaders under their original version line and the native indexed color mask.
- The app cannot list or save a game's textures, so a pack author needs the texture data from somewhere else. A capture mode is the obvious next feature.
- Only 3D textures and 2D letters are replaced. 2D backgrounds and sprites keep their DS art.
- Letters that are blended, faded, touching each other or cut off by the screen edge stay original. So does all text at 1× 3D resolution.
- On ES 3.1 without an indexed color mask, translucent pixels keep the fog flag of what is behind them. The Thor is not affected.
- Input latency, heat and long sessions have not been measured on any build.

## Working with the simulator

- Start Twinleaf33 with `-gpu host`. With software GLES it only has ES 3.0, and OpenGL 3D and packs are off. Guest ANGLE crashes this image.
- A build for one ABI (`-Pandroid.injected.build.abi=x86_64`) lands in `app/build/intermediates/apk/`, not in `outputs`, and needs `adb install -t`. Never ship that APK.
- `settings put global overlay_display_devices 800x600/180` adds a second display. Delete the setting afterwards.
- Debug builds have two launcher entries. Start the library with `am start -n io.github.aquabender.twinleaf.dev/me.magnum.melonds.ui.romlist.RomListActivity`.

## Publishing a release

Only when the owner asks. `gh` is not installed on this PC, so part 3 was published with a git push and a [one-off GitHub Actions job](https://github.com/aquabender/dsEmuRemastered/actions/runs/51825512426):

1. Make a new Git repository outside this one with `core.autocrlf` set to false. Add the release files, SHA256.txt, notes.md and a workflow with `permissions: contents: write`.
2. Let the workflow run on pushes to a temporary branch such as `publish/m3-part3`. It runs `sha256sum --check --strict SHA256.txt`, then `gh release create <tag> --repo "$GITHUB_REPOSITORY" --target <commit> --prerelease --title <title> --notes-file notes.md <files>` with `GH_TOKEN: ${{ github.token }}`.
3. Push only that branch. Read the files back from the public links, compare the hashes and delete the branch.

The inherited main.yaml runs on every push, and release.yaml on every new tag unless a GitHub Actions job made it. Both fail at "Setup Android SDK" in this repository. They do not affect the app or the releases.

## Exact next step

Wait for the owner's result on the seven [Thor checks](docs/TESTS.md#thor-checks). Record them in docs/TESTS.md and docs/PROGRESS.md as the owner's report. If a check fails, start with `adb logcat -s melonDS` and look for "PackShader", "PackCompositor" or "PackLetters".

After that, agree on the next feature with the owner. They added widescreen for commercial games as [Milestone 4](docs/MILESTONE-4.md), to be built in a later commit. Begin with its step 1 once they say so, and settle its open decision before step 4. Texture capture would make packs usable for the owner's own games. Model smoothing, lighting and frame interpolation are the remaining Milestone 3 topics.

To rebuild and test from the repository root in PowerShell:

```powershell
$env:JAVA_HOME = (Get-Item ../jdk-21*).FullName
$env:ANDROID_HOME = (Get-Item ../sdk).FullName
$env:GRADLE_USER_HOME = (Resolve-Path ../gradle-cache).Path
python tools/panel-test/build.py --gallery
python tools/panel-test/gallery_art.py --pack tools/panel-test/Gallery.nds ../prism-gallery-hd.zip
.\gradlew.bat --max-workers=4 :app:assembleGitHubProdDebug :app:testGitHubProdDebugUnitTest :app:assembleGitHubProdDebugAndroidTest
python -B tools/packs/test_glyphs.py ../prism-gallery-hd.zip
```
