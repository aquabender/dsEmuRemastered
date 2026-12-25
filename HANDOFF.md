# Twinleaf DS · Milestone 3 part 2

## What changed and why

The owner reported the previous Prism Ridge preview working on the Thor. This session added a separate Prism Horizon test so the previous fixtures and profiles remain valid. Starting revision was 9a58bc8a. Checkpoints 9ece3fbb and 78be5e95 introduced the scene and fixed map scanout. The final implementation and APK source are 675812abde44f7a83bebb3c0a2d986757b87fbc5. Test results and docs are at 8216a6b3 on thor-dual-screen.

The exact TLWE build and prism-horizon-v1 rule enable a one-frame request through the existing core's conditional code engine. ARM7 vblank is enabled for this fixture. The host checks the expected RDY1 word before replying WID1 in emulated RAM. ARM9 expands the horizontal projection before clipping. A three-lamp HUD on the presented texture selects the 16:9 viewport in the GLES vertex shader. Start, Select and unmarked frames keep 4:3. The live lower chart maps DS pen positions to the visible world. Graphics offers a persistent Camera choice and a temporary Original comparison. The camera does not modify the ROM on disk.

## Exact repository files changed

### Kotlin, including the JNI declaration, embedded GLSL and tests

- `app/src/androidTest/java/me/magnum/melonds/LcdSamplingTest.kt`
- `app/src/main/java/me/magnum/melonds/MelonEmulator.kt`
- `app/src/main/java/me/magnum/melonds/common/opengl/Shader.kt`
- `app/src/main/java/me/magnum/melonds/common/opengl/ShaderProgramSource.kt`
- `app/src/main/java/me/magnum/melonds/impl/layout/ThorPanels.kt`
- `app/src/main/java/me/magnum/melonds/profiles/GameProfile.kt`
- `app/src/main/java/me/magnum/melonds/profiles/GraphicsChoice.kt`
- `app/src/main/java/me/magnum/melonds/profiles/HorizonCamera.kt`
- `app/src/main/java/me/magnum/melonds/profiles/ProfileActivity.kt`
- `app/src/main/java/me/magnum/melonds/ui/emulator/DSRenderer.kt`
- `app/src/main/java/me/magnum/melonds/ui/emulator/EmulatorActivity.kt`
- `app/src/main/java/me/magnum/melonds/ui/emulator/EmulatorViewModel.kt`
- `app/src/main/java/me/magnum/melonds/ui/emulator/RuntimeLayoutView.kt`
- `app/src/main/java/me/magnum/melonds/ui/emulator/model/RuntimeRendererConfiguration.kt`
- `app/src/main/java/me/magnum/melonds/ui/emulator/render/ExternalPresentation.kt`
- `app/src/test/java/me/magnum/melonds/HorizonTest.kt`

### C++ and JNI implementation

- `app/src/main/cpp/MelonDSAndroidJNI.cpp`

### DS homebrew C and ROM builder

- `tools/panel-test/build.py`
- `tools/panel-test/horizon.c`
- `tools/panel-test/panels.c`
- `tools/panel-test/prism.c`

### Profile, documentation and test evidence

- `README.md`
- `docs/PROGRESS.md`
- `docs/TESTS.md`
- `docs/avd/horizon-classic.png`
- `docs/avd/horizon-left.png`
- `docs/avd/horizon-menu.png`
- `docs/avd/horizon-pacing.txt`
- `docs/avd/horizon-reconnected.png`
- `docs/avd/horizon-right.png`
- `docs/avd/horizon-shot.png`
- `docs/avd/horizon-stacked.png`
- `docs/avd/horizon-swap.png`
- `docs/avd/horizon-wide.png`
- `docs/profiles/README.md`
- `docs/profiles/horizon.json`
- `tools/panel-test/README.md`
- `HANDOFF.md`

No Gradle, CMake, dependency, SDK or submodule changes. The native submodule remains at 654270ec019d7311366c5efc09bb1359e8c6223e.

## Build and verification

Passing. Windows JDK 21, Gradle 9.1, SDK and build tools 36, NDK 28.0.13004108 and CMake 3.22.1. The final Gradle build took 1m 30s. All 34 JVM tests and eight Android instrumentation tests passed. No outstanding compiler or NDK errors. The initial ARM9 undefined symbol __aeabi_idiv was resolved with fixed-point math. The initial missing camera response was resolved by installing the ARM7 IRQ handler.

The local bundle is `../Milestone-3-Part-2/`. It contains Twinleaf-DS-debug.apk, Horizon.nds, horizon.json, START-HERE.txt, SHA256.txt and LICENSE. The three payload hashes matched the installed device copies. The v2 debug certificate matches the previous APK. Package io.github.aquabender.twinleaf.dev includes arm64-v8a. The bundle was published afterwards as the [twinleaf-m3-part2-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m3-part2-debug) prerelease. Do not republish it.

- APK SHA-256 `3dd1547a27210c92c0180109682418e93f423b7669e7fd48b3d22af5f385ac4b`
- Horizon.nds SHA-256 `116884c75cf3c23593f0a325687c6b27ba892b296bc8a0f8d3ffdd103c65ee94`
- horizon.json SHA-256 `2d8277febbdead09ed330315b29d997ee8f71ab972123e2c5a1761daf24369b8`

Only use that final ROM digest. Earlier development builds are incompatible. See [the test report](docs/TESTS.md#milestone-3-part-2--prism-horizon) for A/B images, cold launch, profile refusal, touch, swap, scripted scene, disconnect and pacing evidence. The local log is `../local-build/horizon-validation/wide3.log`. The virtual display settings were restored and the AVD and Gradle daemon were stopped.

## Known limitations

- This is a cooperative homebrew camera only. Prism Ridge, Panel Test and commercial titles retain their original aspect. No general camera patches or asset packs.
- On 2026-12-25 the owner confirmed widescreen, OpenGL 2×, touch, swap, menus, Original and sleep on their Thor. Physical latency, heat and sustained pacing have not been measured. See [the report](docs/TESTS.md#thor-verification).
- Android 13 Twinleaf33 was run with software GLES, which exposes ES 3.0. Launching the same AVD with `-gpu host` exposes ES 3.1.
- The AVD host averaged 20.13 ms per presentation in Classic and 28.02 / 26.20 ms in Wide. The wide pass supports Nearest, Linear and Sharp. Other global filters fall back to Nearest on that pass. Wide fitting takes priority over integer scaling for the world.
- Raw DS frames remain 256×192 at native scale. Check the presented output for aspect. The default 2× GL request is gated by device support.

## Exact next step

Verify the existing bundle and list connected devices from the repository root in PowerShell before any more source edits.

```powershell
$env:ANDROID_HOME = (Get-Item ../sdk).FullName
$bundle = (Resolve-Path ../Milestone-3-Part-2).Path
Get-Content "$bundle/SHA256.txt" | ForEach-Object {
    $digest, $name = $_ -split '  ', 2
    if ((Get-FileHash -LiteralPath (Join-Path $bundle $name)).Hash -ne $digest) { throw "Mismatch in $name" }
}
& "$env:ANDROID_HOME/platform-tools/adb.exe" devices -l
```

For a connected Thor, use its explicit serial and install with `adb -s SERIAL install -r ../Milestone-3-Part-2/Twinleaf-DS-debug.apk`. Keep existing saves. Place Horizon.nds in the configured DS folder and horizon.json in Downloads. Follow [the test sequence](README.md#milestone-3-part-2--widescreen). At 1× GL then 2× GL compare Camera 4:3 and 16:9 while keeping filters fixed. Check both beacons, sun, menu, shot, R3, map drags and sleep. Record sustained pacing and heat in docs/PROGRESS.md. If no physical device is connected, keep hardware verification pending.

To reproduce the build from the repo root with ANDROID_HOME set as above, run

```powershell
$env:JAVA_HOME = (Get-Item ../jdk-21*).FullName
$env:GRADLE_USER_HOME = (Resolve-Path ../gradle-cache).Path
python tools/panel-test/build.py --wide
.\gradlew.bat --max-workers=4 :app:assembleGitHubProdDebug :app:testGitHubProdDebugUnitTest :app:assembleGitHubProdDebugAndroidTest
```
