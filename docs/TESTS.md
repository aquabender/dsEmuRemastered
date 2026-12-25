# Twinleaf DS test report

## Milestone 1 scope

The inherited melonDS CPU, graphics, audio, file picker, controller mapper, fast-forward and state implementation are still in use. This fork changes app identity, default save paths, panel assignment and view sizing, touch cancellation and controller defaults. The independent debug activity and homebrew serve different purposes.

## Automated checks

- `gradlew.bat :app:assembleGitHubProdDebug :app:testGitHubProdDebugUnitTest :app:assembleGitHubProdDebugAndroidTest` passed. JVM results include 13 upstream version cases plus five Thor tests. The latter cover the specified 1920 and 1240 widths, integer and sub-native fits, edges, outside taps, clamped drag, one release after repeated cancellation, changing display IDs, reversed host roles, HDMI attachment and stacked fallback. These are logic tests. They do not inject a real Android cancellation during swap.
- On the local API 33 AVD, install the debug and androidTest APKs with `adb install -r` and run `adb shell am instrument -w io.github.aquabender.twinleaf.dev.test/androidx.test.runner.AndroidJUnitRunner`. Three upstream Room migration tests passed.
- Verify the APK with `apksigner verify --verbose` and `aapt dump badging`. Check the ZIP for both `lib/arm64-v8a/libmelonDS-lib.so` and `lib/arm64-v8a/libmelonDS-android-frontend.so`.

## Android 13 simulation

Local AOSP x86_64 virtual device with software GLES, a 720 x 1280 host and an Android overlay. Reproduce only on a disposable AVD.

1. Build the [test ROM](../tools/panel-test/README.md). Use `adb shell mkdir -p /sdcard/Download/DS` and `adb push tools/panel-test/Twinleaf.nds /sdcard/Download/DS/`. Choose Download/DS in the app picker. The direct PATH shortcut needs the scanned library. An external file URI was rejected by Android intent filtering.
2. Run `adb shell settings put global overlay_display_devices 800x600/180`. Pick the triangle as upper. Check the blue cursor and green targets. Run `adb shell dumpsys display` for the current overlay display ID.
3. Send `adb shell input -d ID swipe 90 85 701 510 1500` with that ID. Send `adb shell input keyevent KEYCODE_BUTTON_THUMBR`, draw again on the host and swap back. Use `adb shell input keyevent --longpress KEYCODE_DPAD_RIGHT` to move the cursor.
4. Run `adb shell settings delete global overlay_display_devices`, check stacked output, repeat step 2 and check the stroke remains. Only the AVD's developer overlay is changed.

Observed on the first build: both applications installed together. The picker recognized the original homebrew. The diagnostic launcher displayed distinct patterns on the two windows. The shared tick read 63 on the delayed overlay and 65 on the host in one capture. This does not measure physical scanout. The first gameplay presentation was black. R3 moved touch to the host, where a stroke registered. Removing the overlay retained it and D-pad Right moved the cursor. L3 opened pause and slot 1 created a 19,235,997-byte state file inside the app directory. The test ROM does not implement battery-backed saves.

## Corrected presentation

After the measurement change at 530bda7c the peer reported an 800 x 600 viewport. Android input injection on the overlay drew a diagonal while D-pad Right moved the yellow cursor. R3 moved touch to the host and drawing a second line made an X. Removing the second display stacked both LCDs with the X intact. Recreating it changed display ID 4 to 5 and returned the correct swapped LCDs. Four more swaps, Home and returning to the app retained the drawing. L3 opened pause, slot 2 saved the X, the south button cleared it and loading slot 2 restored it. A clean exit followed by D-pad Down and Button A launched Panel Test from the one-item library. Sleep/wake retained the session.

Spaced taps hit nine targets. Rapid taps sometimes joined on the initial test ROM. Its ARM9 drawing code interpolated between samples when the pen lifted and touched down between frames. The updated ARM7 passes a stroke number to ARM9. A rapid retest yielded nine separate dots. The ROM is silent, so audio remains unverified.

A simulated lower launch with the original host logic caused WindowManager.InvalidDisplayException on the primary display. Stacked fallback worked. The library now requests the appropriate activity display before booting the core. External callers starting EmulatorActivity directly can still encounter stacked fallback when the OS refuses a presentation.

## Final APK

Tested source `b11b931435c445e89710af21c39f7a2c26fe70f5`. SHA-256 `5f868defd0c08adf0c41c1670f464eb822f92082fa4e6f5d0801be4f02dd17a8`. Verified v2 signature, application ID `io.github.aquabender.twinleaf.dev`, label Twinleaf DS, ARM64 frontend and native core, ARMv7 and x86_64. Reinstalled with adb, reran the three instrumentation cases, and checked 18 JVM cases with zero failures or skips.

From a cold start on each display, D-pad Down followed by Android Button A launched the test program. In the lower-launch case the library remained on display 5 and the emulator activity owned display 0, with its touch presentation on display 5. A new diagonal stroke registered in each run. D-pad Left moved the cursor after drawing. The crash log was empty.

[Upper launch](avd/upper-launch.png) / [Lower launch](avd/lower-launch.png) / [Stacked fallback](avd/stacked.png) / [Swapped after reconnect](avd/swapped-reconnect.png)

The small rectangle at the upper left is the virtual secondary display superimposed by Android. It represents the physical lower panel. The overlay caption belongs to Android. The fallback and reconnect images were taken on 530bda7c before changing the library launch policy.

## Milestone 1 hardware checklist

No authorized AYN Thor was attached. Do not sign off on hardware or audio from simulator results.

1. Record Thor model, OS, display modes and firmware. Install the two builds side by side and use copies of the same test program in separate folders. Use the same graphics settings. Confirm launch from both panels, identify symbols, reset to Auto and reconnect with HDMI and recording active. Ensure no gameplay appears on a third display.
2. Use the nine targets. Draw a diagonal while holding Right. Drag outside each boundary. Swap mid-stroke, lift, swap back and look for stray lines. Repeat ten times and repeat across sleep, wake, losing focus, panel off/on, background and resume.
3. Verify all 12 indicators by position. Remap controls and test pause, fast-forward, D-pad library navigation and A confirmation. Confirm no virtual buttons or unintended game inputs during pause.
4. Save a drawing to an empty state slot, clear with B, reload and compare. With user-provided save-capable software, save normally, exit via pause, reopen and check progress. Back up before any import. Verify other apps' files remain unchanged.
5. For both builds run ten minutes each at 60 and 120 Hz where supported. Record emulator speed and audio glitches using suitable audio-capable software. Sample `adb shell dumpsys meminfo PACKAGE` at start and end. Use SurfaceFlinger frame timelines per surface for presentation intervals. Inspect both physical panels for tearing, stalls and latency. Report submitted frames separately from measured presentation. No timings or memory claims are inferred here.

## Milestone 2 test report

**Build** — [9d29b21e](https://github.com/aquabender/dsEmuRemastered/tree/9d29b21e52994400353410506b2dd90b6a730191), package `io.github.aquabender.twinleaf.dev`, same signing certificate as the local Milestone 1 APK. Built with the three Gradle tasks above. Verified v2 signature and both arm64-v8a melonDS libraries. APK SHA-256 `265d9eb965d51c9efaef56c121f6b7e1bc439012d01afc2ed852ea3bb39653fa`.

The fork still uses upstream ROM discovery, the storage picker, save-state repository, settings fragments, input mapper, frame clock and native emulation. Milestone 2 adds the shared grid and details, pause navigation, width rulers, exact per-game profiles, pen tools and OLED styles for the new views.

### Automated passes

- 25 JVM tests passed with no skips. The seven GameProfileTest cases add full-content identity, mismatch and invalid import checks, version migration, override precedence and defaults, radial steering with hysteresis, cancellation, cursor and pad priority and ruler bounds.
- Six tests passed through AndroidJUnitRunner on the API 33 x86_64 AVD. Three Room migration tests and three new PenToolsTest cases used Android views and events to check pad coordinates and release, direct-touch priority with neutral rearming, plus cursor and pad button ownership. These do not measure physical sticks or latency.

### Android 13 simulator

The translucent rectangle at the upper left of each screenshot is Android's 800 × 600 overlay for the lower display. All game content was the original Panel Test homebrew. The following observations span the incremental M2 builds.

1. Opened the [library from the lower display](avd/m2-library.png) and saw the grid on the primary and slots 1 and 2 on the lower display. The OLED theme changed both. R1, Right, A opened Profile. B returned and A launched the selection.
2. Saved Touch Focus with steering, force-stopped, relaunched and observed the touch LCD on top. Imported the sample JSON using the Android picker, added cursor and pad overrides and saved. The [injected L2 plus lower swipe](avd/m2-pad.png) produced an upper diagonal. Exported through the picker and inspected version, identity, base values and both overrides.
3. Opened pause with L3 and used the shoulder, D-pad and A to reach Graphics. Checked both calibration rulers. Reducing the lower width to 98% yielded a centered 784 × 588 viewport and Cancel restored full width. Tapped Resume on the lower display. A swipe performed above while paused left no extra drawing after B resumed.
4. Removed the virtual peer during pause and observed the menu on the host. Restored the overlay with a new display ID. The [reconnected menu](avd/m2-pause.png) matched the screenshot before disconnect byte for byte. Removed the profile and observed [Classic with the original drawing intact](avd/m2-classic.png).

### Physical AYN Thor

The owner confirmed Milestone 1 and Twinleaf.nds working on their Thor. Only the AVD was attached for this build. No Milestone 2 hardware results are claimed. Install over M1 and use the same homebrew. Check both launch panels, focus return with several files, L3 pause, R3 swap, real analog axes, cursor speed, trigger release, direct finger priority, matching ruler widths, sleep and reconnect. Recheck saves, audio and 60/120 Hz behavior from the earlier checklist. Do not assume commercial game compatibility from Panel Test.

### Limitations

- Matching reads the whole unpacked file. Large or remote ROMs may take time. The editor cannot activate unsupported camera, patch or asset-pack backends. Enhanced stays unavailable and the LCDs keep their aspect ratio.
- If no assigned upper/lower pair can be used, library details remain accessible by long-press or shoulder on the host. Full settings and state pickers are Android screens. The new OLED palette applies to the library, pause actions and profile editor.
- Physical calibration and analog behavior need hardware checks. AVD input injection cannot measure real controller latency or confirm the Thor's axis conventions.

## Milestone 3 · sharper graphics

The pinned native core already has software and GL renderers and the GL scale control. The fork adds exact-game overrides, independent logical LCD filters, a Sharp display shader, guarded sampling across the shared texture, comparison controls, timing diagnostics and the original Prism Ridge fixture. The core, native clock, simulation and audio paths remain unchanged.

### Verified preview build

- Source [eea54875](https://github.com/aquabender/dsEmuRemastered/tree/eea54875d6c5b4c52e87d056b1a5ad0d9e160053). Package `io.github.aquabender.twinleaf.dev`. APK SHA-256 `e89626fac47f23c140daed55968c752ab70b2bf0d640c8b28d1666480e25d98b`. The APK verified with v2 signing and the same signer as M2. It contains both ARM64 melonDS libraries and installed as an update on API 33.
- The three Gradle tasks above succeeded. All 30 JVM cases passed, including every supported scale, invalid override handling, original/profile restoration, old-profile inheritance and timing window reset. All eight Android tests passed. Two render the real display pass in a GLES pbuffer with synthetic 1× and 2× textures. Bright green separators verify that linear interpolation does not bleed into the LCD edges. The tests also check sharp versus linear edge pixels after swapping. This exercises final sampling independently of native 3D scaling.
- [Graphics tab on the simulator](avd/prism-graphics.png). The ES 3.2 scale selector was inactive. The saved choices survived an update and the imported prism.json restored the same mixed reference. Local PNG SHA-256 `6a31c6bd211c5bfbe45dc810d156580c43adcb92952a2a98e4dba3273e350e74`.

### Repeatable scene and presentation samples

Use scripts and controls in [Prism Ridge](../tools/panel-test/README.md). The [M2 reference](avd/prism-m2.png) is the scene after reset. The upper crystal is DS polygon geometry. The other LCD uses native bitmap text and resolving patterns. The Android overlay represents the second physical screen. Screen captures in this table show the static reset frame. Timings were taken while spinning the model.

Single 20-second samples on the API 33 x86_64 SwiftShader AVD using the software renderer at 1×, a 720 × 1280 host and 800 × 600 peer. Measurements on the M2 release and graphics checkpoint 303fc1bb use the same ROM and pace.py. The Android compositor reports separate presentation timestamps for each layer. Times in milliseconds, rounded to two decimals.

| Top / touch filter | Host mean | Host p95 | Peer mean | Peer p95 |
| --- | ---: | ---: | ---: | ---: |
| M2 reference | 27.63 | 37.22 | 27.60 | 37.21 |
| Nearest / Nearest | 28.52 | 42.50 | 28.44 | 42.36 |
| [Linear / Linear](avd/prism-linear.png) | 28.39 | 42.46 | 28.31 | 41.82 |
| [Sharp / Sharp](avd/prism-sharp.png) | 28.03 | 41.36 | 27.98 | 41.52 |
| [Sharp / Nearest](avd/prism-mixed.png) | 29.67 | 44.50 | 29.65 | 44.48 |

- These short samples vary with host load. The M3 p95 intervals exceeded the M2 sample. No speedup or sustained device performance is established.
- Original and Nearest reproduced the M2 reference exactly. Linear softened the stripes. The standard deviation of the captured green channel on the stripe patch (x 26–127, y 112–170) was 71.9 for Nearest, 43.9 for Linear and 66.3 for Sharp. This is a contrast check on the overlay, not a general quality score.
- In the mixed view, comparing with M2 found 63,603 changed host image pixels and zero changed overlay pixels. Swapping moved the filter difference to the peer only. Swapping back restored the entire capture. DS A restored each static frame after DS X animation.
- Original changes renderer and display filters temporarily. The native configuration is updated on the emulator thread. The comparison does not replace textures or change the touch map.

### Final APK · 90-second simulator run

After a cold boot, the installed APK and ROM matched the packaged SHA-256 digests. The initial Sharp / Nearest capture matched the mixed reference exactly. With Prism Ridge rotating, `python tools/panel-test/pace.py emulator-5580 --seconds 90` completed with overlapping timestamp histories throughout. The [saved output](avd/prism-90s.txt) is from this complete run. Earlier interrupted or unrecorded attempts were excluded.

| Surface | Intervals | Mean | Median | p95 |
| --- | ---: | ---: | ---: | ---: |
| Host | 4,827 | 18.70 ms | 17.26 ms | 31.36 ms |
| Peer | 4,901 | 18.41 ms | 17.22 ms | 30.76 ms |

The [pause readout](avd/prism-90s.png) showed 60 emulated fps and 15.1 ms submission p95 over the last 240 callbacks. The table measures Android presentation intervals over the longer run. Total PSS rose from 278,752 to 281,508 KiB. Two readings cannot establish a memory trend. The earlier 20-second samples ran under different host conditions. Results do not establish a speedup or predict physical Thor timing.

### Physical testing still needed

The owner reports M2 working on the AYN Thor. For this run only Twinleaf33 was attached. Its ES 3.0 context cannot run the ES 3.2 DS OpenGL renderer. The following checks need the Thor.

1. Keep display refresh, brightness, power mode, layout and game scene fixed. Use Prism Ridge in Classic with rotation off, press DS A and release. Capture Original. Import prism.json or choose Sharp above and Nearest below. Compare with 1× GL and 2× first, then step through the supported scales individually. Check the sun, crystal edges and tiny letters. A larger internal scale should refine polygon edges without changing the chart or the viewport.
2. For each setting, warm up with X rotation, then run ten minutes. Record emulator FPS and submit p95 when pausing. This statistic includes drawing and swapping the active buffers. For presentation pacing also run pace.py with --seconds 600 if ADB layer timestamps are available. Record tearing, audio with an audio-capable test, heat, and memory with adb shell dumpsys meminfo io.github.aquabender.twinleaf.dev before and after. Stop increasing scale on instability and use Original.
3. Use high-frame-rate video to count frames between a visible button press and the lower indicator lighting. Repeat at least ten presses per mode at a fixed refresh rate. Compare medians. No end-to-end input latency was measured on the AVD.
4. Recheck R3, sleep and resume, and another game's profile. Use profile restores saved filtering. Removing Prism Ridge's profile must leave Panel Test unchanged. The following section covers widescreen. Packs, model changes, lighting and interpolation remain future work.

## Milestone 3 part 2 · Prism Horizon

Source [675812ab](https://github.com/aquabender/dsEmuRemastered/commit/675812abde44f7a83bebb3c0a2d986757b87fbc5). The DS CPU, clip planes, code engine, software and GL 3D backends come from the existing core. This update adds a cooperative ARM9 camera, an ARM7 vblank receiver, exact profile gating, queued JNI code changes and per-frame GLES composition on the logical top LCD. It does not change commercial game rendering.

### Automated checks

- Built `:app:assembleGitHubProdDebug`, `:app:assembleGitHubProdDebugAndroidTest` and `:app:testGitHubProdDebugUnitTest` with the pinned toolchain. All 34 JVM tests passed, including four new tests for exact identity, Original mode, trim, cutouts, stacked layout and swapping.
- AndroidJUnitRunner on Twinleaf33 passed eight tests. LcdSamplingTest now exercises both 1× and 2× synthetic textures, all three supported filters and both LCD orders. Incomplete lamps, complete lamps and a subsequent missing lamp must switch bounds correctly without affecting the touchscreen. These tests exercise the real final GLES draw pass with synthetic inputs.
- The final fixture digest is `116884c75cf3c23593f0a325687c6b27ba892b296bc8a0f8d3ffdd103c65ee94`. The original two ROMs kept their published digests. An interim APK pinned to an older Horizon digest hid Camera and refused the newer profile with the same TLWE header.

### Android 13 virtual device

Tested the x86_64 APK on a 1280×720 host and 800×600 virtual peer. Android overlays the peer at reduced size on the host in these screenshots. The Thor has separate displays. Imported horizon.json through the system picker. Software 3D ran at 1× because this AVD exposes ES 3.0.

- [Classic with Sharp](avd/horizon-classic.png) covers x=160…1119. [Wide with Sharp](avd/horizon-wide.png) covers x=0…1279. Both retain all 720 rows. The two previously clipped beacons are visible. A scan of the solid sun pixels above the mountains measured 198×190 and 200×190 respectively. The lower edge is partly occluded by the ridge. A simple horizontal stretch would have made the original 198-pixel span about 264 pixels.
- [Start menu](avd/horizon-menu.png) and [Select shot](avd/horizon-shot.png) returned to the centered 960×720 frame. After the shot, DS A reset and Use profile each restored the saved wide capture byte for byte. Original matched the default unprofiled shot. The Graphics Camera action saved each aspect while retaining Sharp.
- Dragged from the center to the right on the peer, swapped with R3, dragged left on the host and swapped back. The [right](avd/horizon-right.png) and [left](avd/horizon-left.png) views show the crystal and chart cursor moving together. The [swapped view](avd/horizon-swap.png) keeps the touch image 4:3.
- Cold launch restored the identical wide frame. Removing the virtual peer on a 720×1280 host showed [both LCDs stacked](avd/horizon-stacked.png). [Reconnecting](avd/horizon-reconnected.png) restored separate outputs. Launching Prism Ridge reproduced the earlier prism-mixed.png SHA-256 exactly.

### Pacing and limits

Ran `python tools/panel-test/pace.py emulator-5580 --seconds 45` with rotation enabled after a three-second warmup. Changed only Camera through Graphics, keeping Sharp above and Nearest below. These are [SurfaceFlinger presentation intervals](avd/horizon-pacing.txt) in milliseconds.

| Run | Host mean | Host p95 | Peer mean | Peer p95 |
| --- | ---: | ---: | ---: | ---: |
| Wide | 28.02 | 46.39 | 28.01 | 46.39 |
| Classic | 20.13 | 33.18 | 20.03 | 32.84 |
| Wide repeat | 26.20 | 41.43 | 26.18 | 41.40 |

The wider view presented more slowly on this simulated GPU. Host activity varied, including a Git push during the first run. The repeat also took longer than Classic. The measurements do not isolate the cause or predict Thor performance.

### Thor verification

On 2026-12-25 the owner ran this build on their AYN Thor and reported that every requested check passed:

1. The lower map said WIDE, both beacons were visible and the sun was round.
2. The Graphics tab reported OpenGL 2×. Spinning the scene showed no flicker, missing shapes or wrong colors. This is the first confirmation of the ES 3.2 DS renderer on hardware. The simulator runs had only covered software 3D.
3. Dragging the map moved the crystal, before and after an R3 swap.
4. Start and Select showed 4:3 and returned to wide.
5. Original returned to 4:3 and Use profile restored widescreen.
6. Both screens and touch worked after sleep and wake.
7. Another game looked and played as before.

This is the owner's report. No captures, frame times, temperatures, memory figures or input latency measurements were supplied, and no ten-minute run was requested. Those remain open. To measure them, compare Camera 4:3 and 16:9 with matching filters at 1× and 2× GL, using the same power and refresh settings.
