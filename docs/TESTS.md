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

## Milestone 3 part 3 · HD packs

Source [f6a27eeb](https://github.com/aquabender/dsEmuRemastered/commit/f6a27eeb). Tested with [Prism Gallery](../tools/panel-test/README.md#prism-gallery) and its pack. APK SHA-256 `841f92e3dee3a03df54bb35b0ad780a7246b0b477114ddb464e58a5058b69303`, same signer as part 2.

### Automated checks

- The app builds for arm64-v8a, armeabi-v7a and x86_64. All 41 JVM tests passed. Seven are new and cover pack import: exact game match, file names, sizes, limits, damaged images and keeping the installed pack when an import fails. All eight instrumentation tests passed.
- `tools/packs/test_glyphs.py` draws text into a synthetic DS screen and checks what the letter search finds. It covers every glyph, punctuation, a missing glyph, text over 3D, plain lines and dots, brightness fades, a shadowed font and the screen edges. 526 letters with one wrong pixel were all refused. It also passed with undefined behavior checks on.
- All 12 new or changed shaders compile offline with the NDK's glslc as OpenGL ES 3.1 and 3.2. The simulator only runs them as 3.1.
- Building the ROM and the pack again gave identical files.

### Android 13 virtual device

Twinleaf33 (x86_64) with `-gpu host`, OpenGL ES 3.1, both LCDs stacked on 1080×1920 unless noted. "Identical" means every pixel of the capture matched.

| Check | Result |
| --- | --- |
| [Pack at 4×](avd/gallery-compare.jpg) | 9 of the 10 textures on screen replaced. The tenth is the ORIGINAL sign, which the pack leaves out. 247 letters replaced, which is all of them except the two `&` |
| [Palette](avd/gallery-palettes.jpg) | Teal and crimson banners use their own images. Gold is not in the pack and shows DS art. [The ink](avd/gallery-letters.png) follows each palette. Three presses return to an identical picture |
| Move | Only the VRAM label changes |
| Spacing and wrapping | Letters sit exactly where the game put them, across three wrapped lines |
| Transparency | Fern edges, tinted glass, lamp glow and tapestry fringe look right by eye |
| [Original](avd/gallery-menu.png) | Identical to the software renderer without a pack. Use profile returns to an identical HD picture |
| Spin, Reset, Home and back | Replacement stays complete in motion. Reset and returning to the app are identical |
| Save state, load state, reset game | Identical |
| Pack with only a font | Letters as with the full pack, textures original |
| Image or font sheet that cannot be decoded | Only that part keeps its DS art |
| Wrong game, damaged zip | Refused with the reason. Nothing installed |
| Pack in the profile but not installed | A message says so and the game keeps its original art |
| Another game in the same session | Prism Ridge at 4× is identical to a run without packs |
| Prism Ridge and Horizon without a pack | Software and 4× are identical before and after the letter and precision changes |
| [Two displays](avd/gallery-dual.jpg) | Each panel shows its own LCD, and touch works on the lower one |
| Update from the part 2 release | Installs as a normal update and keeps a saved profile. The library and Prism Gallery open without a crash |
| 54 pack switches in one run | Memory went from 283 to 291 MB and stopped rising after the first 24 |

All four files in the [published pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m3-part3-debug) were read back from their public links and match the tested files.

OpenGL without a pack is about 4 levels of 255 darker than the software renderer. The core drops the lowest color bits, and that has not changed. With a pack the difference is about 2 levels.

### Pacing and limits

Crate spinning, 1080×1920 host with an 800×600 virtual second display, 12 seconds per run. The [full record](avd/gallery-pacing.txt) has both rounds.

| Run | Host mean | Host p95 | CPU per second |
| --- | ---: | ---: | ---: |
| Software 1× | 16.69, 16.66 | 18.60, 19.17 | 712, 697 |
| OpenGL 4× | 16.66, 16.67 | 19.00, 18.56 | 587, 549 |
| OpenGL 4× with pack | 16.67, 16.67 | 18.45, 18.92 | 591, 620 |
| OpenGL 4× with pack, 45 s | 16.67 | 18.03 | 484 |

Times are in milliseconds. All runs held 60 frames per second. This PC's GPU does the drawing here, so the numbers do not predict the Thor. The letter search runs only when a 2D picture changes. A full page of text took about 0.5 ms on this PC, and 16-color noise, its worst case, about 2 ms. Input latency was not measured.

### Thor verification

On 2026-12-25 the owner installed the pre-release on their AYN Thor. They imported the pack through **HD pack → Import zip** and reported that everything seems to be working fine. They did not go through the checks one by one and supplied no captures or measurements. These were the requested checks:

1. The update installs over part 2. The profile and the pack import, and the HD pack row says 10 textures and 69 letters.
2. The room and the text are smooth. The ORIGINAL sign, the `&` and the gold banner keep their DS pixels.
3. Graphics shows OpenGL 4×, 9 of 10 textures, 247 letters and about 60 fps.
4. Spin is smooth. Move changes nothing but the VRAM label. Reset returns to the start.
5. Original and Use profile switch cleanly, and so does R3.
6. The picture is still right after sleep and wake.
7. One of the owner's own games plays as before, with and without OpenGL.


## Milestone 4 · widescreen for commercial games

Source [7b470fcb](https://github.com/aquabender/dsEmuRemastered/commit/7b470fcb). Tested with [Prism Road](../tools/panel-test/README.md#prism-road), an original scene that works like a commercial game. **No commercial game has been run.** APK SHA-256 `2ed902f8010c00033bef2c9a1670a317de7035db38df5929cd5c7f3ad158fbc8`, same signer as part 3.

### Automated checks

- The app builds for arm64-v8a, armeabi-v7a and x86_64. All 48 JVM tests passed. Seven are new and cover the patch list, version matching, profiles and the wide layout. All eight instrumentation tests passed.
- `tools/widescreen/test_widescreen.py` runs the patch runner and the picture measurement in the simulator, without a game or OpenGL. All 139 checks passed. Five copies with a deliberate mistake all failed, as they should.
- `tools/widescreen/convert.py` runs each of the 337 published patches and its converted line on the same made-up memory: untouched, already patched, and with each number damaged in turn. The results were always equal. This proves the conversion, not the patches.
- Building all five test scenes again gave identical files. Road.nds has SHA-256 `067f7d97f79fb32eb014ed2f02df5a7947ed71121884376c6ccd286248ff2bd4`.

### Android 13 virtual device

Twinleaf33 (x86_64) with `-gpu host`, OpenGL ES 3.1, 1920×1080 with an 800×600 virtual second display unless noted. "Identical" means every pixel of the capture matched.

| Check | Result |
| --- | --- |
| [Three shapes](avd/road-compare.jpg) | The picture is 1440, 1728 and 1920 pixels wide at 4:3, 16:10 and 16:9. The sun is 283 pixels wide in all three. One pair of posts appears at 16:10 and the other at 16:9. The game itself reads 1.333, 1.600 and 1.778 |
| Menu and film scene | Shown at 4:3 by themselves. The road is wide again afterwards |
| Original, Use profile | 1.333 at 4:3, then 1.778 at 16:9 |
| Save state made while wide | The file holds the game's own 1555 in both places. It loads with widescreen off and at 16:10 |
| Rewind | Stays wide. In Original, going back to a wide moment gives 1.333 at 4:3 |
| Reset, sleep and wake, R3 | Stay wide. After R3 the wide picture is centered on the other display |
| Touch | Seven pen points land within 0.3 DS pixels of the target, the same at 4:3 and 16:9 |
| Software and OpenGL renderer, all three filters | Right width and round sun |
| One display, stacked upright and sideways | Right width and round sun |
| JIT recompiler on and off | Identical pictures |
| Another version of the scene | The button says **No patch**, the profile editor shows the version, and the picture stays 4:3 |
| Different numbers in the game | "Widescreen is waiting for the game". Memory is untouched and the picture stays 4:3 |
| Hardcore mode | With 16:9 in the profile, the picture and the game stay at 4:3 and the menu says "Widescreen is off in hardcore mode". Tested offline with a made-up login, not with a real RetroAchievements account |
| HD pack at 16:9 | [Prism Gallery](../tools/panel-test/README.md#prism-gallery) with its lens width moved to a number in memory: the room continues on both sides, and 9 of 10 textures and 247 letters are replaced, the same as in part 3 |
| Single instructions | An original scene with the list entry of Metroid Prime Hunters is 16:10. Its save state has the original instructions, and Original puts them back. This is not a test of that game |
| Profile editor | Offers Off, 16:10 and 16:9, and Save applies to the running game. A game with only 16:10 says 16:10 even if its profile asks for 16:9 |
| All five test scenes with widescreen off | Identical to the build before this milestone, in software and at 4×. The simulator's window title and the moving tick of Panel Test were left out |
| Update from the part 3 release | Installs as a normal update and keeps the profile. A state saved by part 3 loads at 16:9 |
| Crashes | None in any run |

All three files in the [published pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m4-debug) were read back from their public links and match the tested files.

### Pacing and limits

Driving through Prism Road, 12 seconds per run, two rounds. These are presentation intervals on the main display.

| Run | Mean | p95 | CPU per second |
| --- | ---: | ---: | ---: |
| Software, 4:3 | 16.73, 16.67 | 18.84, 18.88 | 739, 686 |
| Software, 16:9 | 16.69, 16.66 | 19.17, 18.83 | 724, 740 |
| OpenGL 4×, 4:3 | 16.67, 16.66 | 18.78, 18.96 | 575, 658 |
| OpenGL 4×, 16:9 | 16.67, 16.72 | 18.83, 18.93 | 672, 675 |
| OpenGL 4×, 16:9, 75 s | 16.67 | 18.96 | |

Times are in milliseconds. All runs held 60 frames per second, so the wider view does not change the pacing. It takes a little more CPU time, on average 9% with OpenGL and 3% in software, because the game draws more objects. A separate three-minute run averaged 17.50 ms with a p95 of 25.29 ms while files were being built on the same PC. Memory went from 301 to 303 MB in it, and the picture was still right at the end. This PC's GPU does the drawing here, so the numbers do not predict the Thor. Input latency was not measured.

A commercial game can behave differently from the test scene. The patches were made for the 3DS, and nobody has checked them in this app. The 16:9 values are calculated and have never been used in these games.

### Thor verification

Not done yet. Requested checks:

1. The update installs over part 3, and profiles and saves are still there.
2. Prism Road at 16:9 fills the upper screen. The sun is round, two posts stand on each side, and the lower screen says 1.778.
3. DS Start and DS Select switch to 4:3 by themselves, and the road comes back wide.
4. Original and Use profile switch cleanly. So does R3, and touch still follows the pen.
5. The picture is still wide after sleep and wake.
6. At least two of the owner's own games from [the list](WIDESCREEN.md#games-at-1610-and-169). Are round things round, does the game show more at the sides, and do things pop in at the edges? Is a menu or film scene ever stretched?
7. One game with widescreen off plays as before.


## Milestone 5 · widescreen without a patch

Source [1de77637](https://github.com/aquabender/dsEmuRemastered/commit/1de77637). Tested with [Prism Isle](../tools/panel-test/README.md#prism-isle), an original scene that is played on the touch LCD. **No commercial game has been run.** APK SHA-256 `857497d811156787cc3071a5d1f80312bc772ced6c99f024111b2ad96c574474`, same signer as Milestone 4.

### Automated checks

- The app builds for arm64-v8a, armeabi-v7a and x86_64. All 53 JVM tests passed. Five are new and cover the choices for each game, the profile field, the picture beside an LCD and touches there. All eight instrumentation tests passed.
- `tools/widescreen/test_widescreen.py` runs 24,794 checks of the wide view in the simulator, without a game or OpenGL: the cut, the position of every corner, skies and fades, saved states, and what the 2D layers say about the sides. All passed. So did the 139 checks of the patch runner. Fifteen copies with a deliberate mistake all failed, as they should.
- The three new shaders compile as OpenGL ES 3.1 and 3.2. The simulator only has 3.1.
- Building the other five test scenes again gave identical files. Isle.nds has SHA-256 `058aa59712cbd39a933f8202d15fb37c970d2c58d798fa09584a710ecefab8f9`.

### Android 13 virtual device

Twinleaf33 (x86_64) with `-gpu host`, OpenGL ES 3.1. "Identical" means every pixel of the capture matched.

| Check | Result |
| --- | --- |
| [Shape](avd/isle-compare.jpg) | On a 1920×1080 picture 4:3 is 1440 pixels wide and Wide 3D is 1920. The balls are 103 by 104 pixels in the middle and 103 by 103 at the side, and the sun is 277 by 278 in both |
| The middle, compared with 4:3 | The other LCD is identical. In the 3D picture up to 19.8% of the pixels differ a little. At most 0.46% differ by more than 8 of 255 and 0.02% by more than 32. Surfaces that cross the old border are now cut further out, so they are split into other triangles and shaded slightly differently |
| Hearts, button and text | Same place and shape as at 4:3 |
| Four views, six effects | 3D fade, 2D fade, brightness and tint go on at the sides. A window closes them. The backpack and the menu are 4:3, and the world is wide again at once |
| What the game leaves out | With nothing or only the box test of the DS, the objects at the sides are there. With its own 4:3 test the game leaves most of them out, as expected |
| 3D on both LCDs | Both get sides. They are the same in six captures in a row |
| Touch | The tapped gems turn white, with the picture on the small screen and on the big one. The scene reads the pen within one DS pixel of the target. Touches beside the LCD read 0 and 255 on the right line |
| Two screens with the pixel sizes of the Thor, 1920×1080 and 1240×1080 | With the island on the lower one, the picture there is 4:3 and Graphics says "Wide 3D needs the upper screen. R3 swaps the pictures". After R3 the island fills the upper one |
| One tall display | 4:3, and Graphics says "Wide 3D has no room beside the picture" |
| Original and Use profile | Software at 4:3, then identical to before |
| Rewind, sleep and wake | Identical to before. The small pictures of rewind show the DS picture without distortion |
| Save states | A state made with Wide 3D loads at 4:3 and the other way round. States also work in both directions between this build and Milestone 4. Identical pictures |
| 3D at 1×, 2×, 4× and 8×, all filters | Right shape and no seams |
| HD pack | [Prism Gallery](../tools/panel-test/README.md#prism-gallery) with its pack: the room goes on at both sides with the sharp textures, and the letters are the same |
| Other scenes with Wide 3D | Prism Gallery and Prism Road get wider. Prism Ridge, Prism Horizon and Panel Test stay 4:3, because they have nothing beside the LCD |
| Hardcore mode | The picture stays 4:3 and the menu says "Widescreen is off in hardcore mode". Tested offline with a made-up login, not with a real RetroAchievements account |
| Profile editor | Offers Off and Wide 3D, and for a game with a patch also 16:10 and 16:9. With Off, a game without a patch shows its version code |
| All five older scenes with widescreen off | Identical to Milestone 4, in software and at 4× |
| Profile applied during the first frame | The build of Milestone 4 can lose it and then starts at 1×. With that order forced, it happened in 4 of 4 starts before the fix and in 0 of 4 after it |
| Update from Milestone 4 | Installs as a normal update and keeps profiles and states |
| Crashes | None in any run |

### Pacing and limits

Prism Isle at 4×, eight seconds per run, three rounds in turn. These are presentation intervals on the main display in milliseconds.

| Run | Mean | p95 | CPU per second |
| --- | ---: | ---: | ---: |
| Milestone 4, 4:3 | 20.69, 20.75, 21.86 | 33.29, 33.11, 34.47 | 590, 611, 685 |
| This build, 4:3 | 20.78, 20.58, 21.35 | 33.14, 32.87, 33.78 | 636, 564, 640 |
| This build, Wide 3D | 20.59, 20.87, 22.27 | 32.30, 33.51, 34.06 | 615, 597, 731 |

The three do not differ by more than the runs of one build do. Every run missed frames, also with Milestone 4, while other programs were using this PC. So this shows no slowdown, but it is not a clean 60 frames per second either. This PC's GPU does the drawing here, and the numbers do not predict the Thor. Input latency was not measured.

A commercial game can behave differently from the test scene. It may leave out more at the sides, or do something with its picture that the scene does not cover.

### Thor verification

Not done yet. Requested checks:

1. The update installs over Milestone 4, and profiles and saves are still there.
2. Prism Isle with Wide 3D: after R3 the island fills the upper screen. The balls are round, and the hearts keep their shape.
3. Tapping the gems on the upper screen turns them white.
4. The menu (DS Start) is 4:3. With 3D on both screens (DS Select) and with the effects (DS B) nothing flickers.
5. Original and Use profile switch cleanly, and the picture is right after sleep and wake.
6. At least one of the owner's own games, if possible Phantom Hourglass with the touch picture on the upper screen. Is the world wider? Do things pop in or go missing at the sides? Does the picture ever flicker, or stay wide in a menu?
7. The same game at the 3D resolution the owner likes. Does it still run at full speed?
8. One game with widescreen off plays as before.


## Milestone 5, update 1 · Phantom Hourglass

Source [abe10a44](https://github.com/aquabender/dsEmuRemastered/commit/abe10a44). After installing Milestone 5 the owner reported from their Thor that the sides are wrong on land in Phantom Hourglass, and that the game is fine with widescreen off. That is the first result for a commercial game in this project.

The owner supplied their own copy of the USA version, code AZEE, revision 0, header checksum 4D56, for tests in the simulator. The game, its save states and all pictures from it stay outside of the repository. APK SHA-256 `3cda65e0220181287f120c139a9ec2d8239d3158a37b50ac0a586fde1b589eba`, same signer as before. [Milestone 5](MILESTONE-5.md#update-1) lists the faults and the fixes.

### Automated checks

- The app builds for arm64-v8a, armeabi-v7a and x86_64. All 53 JVM tests and all eight instrumentation tests passed. No Kotlin code has changed since Milestone 5.
- `tools/widescreen/test_widescreen.py` now runs 25,682 checks of the wide view. New are flat sprites, black strips, masks with a hole, where the view ends, holes in all seven texture formats of the DS, trimmed borders, torn edges and text boxes. All passed, and so did the 139 checks of the patch runner. Of 39 copies with a deliberate mistake all failed, as they should.
- `tools/widescreen/scene_test.py` is new. It plays six situations from Phantom Hourglass and a painted sky in [Prism Isle](../tools/panel-test/README.md#prism-isle) and checks the sides. All ten checks passed. The published build fails eight of them.
- The changed shader compiles as OpenGL ES 3.1 and 3.2. The simulator only has 3.1.
- Isle.nds has SHA-256 `54ed72116db84e67817410626bd1015ac196ea838ccd1d13b4f9c2d61d98f75c`. The other five test scenes have not changed.

### Phantom Hourglass in the simulator

Twinleaf33 (x86_64) with `-gpu host`, OpenGL ES 3.1, 3D at 4×. Both LCDs were on one display of 1920×1080 pixels, with the touch LCD on top. The game was played from its beginning to the second room of the mountain cave. For these tests only, a recorder saved every finished picture of a scene, and a script searched the pictures for edges at the old border. It is not in the app.

| Place | Result |
| --- | --- |
| Beach, village, river, waterfall and broken bridge | The world goes on at both sides. No cut bushes or other objects |
| Houses and doors | The circle closes and opens evenly. For one game frame, a thirtieth of a second, it can be cut straight at the old border by up to six pixels |
| Film scenes: ship, houses, monsters, doors, chests and keys | They go on at both sides, with black bars only above and below |
| Storage cave, bridge room, mountain cave, fights | Right, also with light beams, smoke and fades |
| Text boxes, signs, writing on a sign, sword lesson | They end on the LCD. The world goes on beside them |
| Pages of the story, Collection, Game over | 4:3 with black sides |
| Menu and the map that slides over the world | They end on the LCD. The world goes on beside the map until it covers the picture. Then the sides are black |

Black areas beyond the walls of caves and houses are the game's own. It leaves them black inside of the 4:3 picture too. Not seen: the Temple of the Ocean King, the sea and everything later in the game.

### Older features

| Check | Result |
| --- | --- |
| Prism Isle, the four older views and five effects, with Wide 3D and at 4:3 | Identical to the published build in 18 captures |
| Prism Isle with all nine filters, and with 3D at 1×, 2× and 8× | Identical to the published build |
| The five older scenes with widescreen off, in software and at 4× | Identical to Milestone 4 |
| Rewind, reset, sleep and wake | Identical to before |
| Save states with Wide 3D and at 4:3, in both directions | Identical, apart from Android's own "Loaded" message on top |
| Touch in Prism Isle with Wide 3D | Five gems were tapped, and each turned white. A tap beside the picture acts at its edge |
| 3D on both LCDs, then the menu | Steady in six captures. The menu is 4:3, and the world is wide again after it |
| Hardcore mode | Stays 4:3 and says so |
| Crashes | None in any run |

### Pacing

At 4×, eight seconds per run, both builds in turn. These are presentation intervals on the main display in milliseconds.

| Run | Mean | p95 | CPU ms per second |
| --- | ---: | ---: | ---: |
| Prism Isle, published build, Wide 3D | 16.66, 16.67, 16.66 | 18.75, 18.77, 19.53 | 779, 761, 689 |
| Prism Isle, update 1, Wide 3D | 16.70, 16.81, 16.66 | 19.92, 19.71, 19.60 | 695, 782, 686 |
| Phantom Hourglass, village, published build, Wide 3D | 16.67, 16.67, 16.67 | 19.17, 19.12, 18.72 | 965, 963, 810 |
| Phantom Hourglass, village, update 1, Wide 3D | 16.70, 16.67, 16.73 | 20.32, 20.48, 19.24 | 902, 938, 816 |
| Phantom Hourglass, village, update 1, 4:3 | 16.67, 17.20, 16.67 | 18.84, 19.54, 18.90 | 927, 873, 742 |

Wide 3D stays at about 60 frames per second in every run, and the update is not slower. One run at 4:3 lost some frames, and the next one did not. This PC's GPU does the drawing here, so the numbers do not predict the Thor.

### Thor verification

On 2026-12-26 the owner played Phantom Hourglass on their AYN Thor with the pre-release of [Milestone 6, part 1](#milestone-6-part-1--one-menu-with-tabs), which has these fixes too. With Wide 3D and the touch picture on the upper screen they walked around on land and reported that all of this passed:

- Bushes and trees at the sides are whole.
- Text boxes appear only once.
- Film scenes fill the screen.
- At doors the sides go dark together with the picture.

They supplied no captures or measurements. These were the requested checks. The Temple of the Ocean King, other islands, the sea, the speed and other games have not been reported:

1. The update installs over Milestone 5, and profiles and saves are still there.
2. Phantom Hourglass with Wide 3D and the touch picture on the upper screen: bushes at the sides are whole, and nothing is smeared or cut at the old border.
3. Doors, story pages, text boxes and the map: the sides look like in the table above.
4. Places that were not seen here: the Temple of the Ocean King, other islands and the sea. If something is wrong there, a photo and the place help. A copy of the save file helps even more.
5. The game at the 3D resolution the owner likes. Does it still run at full speed?
6. If possible one more of the owner's games, with Wide 3D and with widescreen off.

## Milestone 6, part 1 · one menu with tabs

Source [224dc764](https://github.com/aquabender/dsEmuRemastered/commit/224dc764). The first three steps of [Milestone 6](MILESTONE-6.md): the parts of the new menu, the menu in the game, and changes that are visible at once. APK SHA-256 `292c2982302a6e27916c940f5c1df5218629a50f12742cbd3c95045162090913`, same signer as before.

### Automated checks

- The app builds for arm64-v8a, armeabi-v7a and x86_64. All 59 JVM tests passed. Six of them are new: where the pad goes on a page, the facts from a cartridge header, triggers that are never shared, and the size limit of a profile file.
- All eight instrumentation tests passed. So did the 139 checks of the patch runner, the 25,682 checks of the wide view and the ten checks of `tools/widescreen/scene_test.py`. They were repeated because the loop of the emulator has changed.
- `tools/menu/menu_test.py` is new. It opens the menu over Prism Isle in the simulator, uses it and checks what happened in the app's files, in the picture and in Android's list of playing sounds. All 46 checks passed.

| Part | Checks | What it does |
| --- | ---: | --- |
| games | 9 | Opens the menu, saves, loads and deletes a state, stops the game |
| settings | 13 | Upper screen, Wide 3D, 3D resolution, both filters, Original, volume, stylus stick, cheat switch, dark look, profile reset, pad after touch |
| pad | 5 | A virtual gamepad with a cross that is an axis, a cross that is reported twice, a held stick, and the stick on the Controls tab |
| panels | 10 | Menu on the lower panel and game on the upper one, changes that are visible at once, whole pixels, a panel that goes away and comes back, sleep |
| touch | 9 | A finger on the lower panel: Reset, a tab, a pill, a switch, the X. One panel and both again, also when nobody has said which one is the upper |

### Tried by hand in the simulator

Twinleaf33 (x86_64) with `-gpu host`. The panel sizes were those of the Thor, 1920×1080 above and 1240×1080 below.

| Check | Result |
| --- | --- |
| All nine tabs at 620, 450 and 400 dp width and on a 16:9 display, light and dark | Readable and reachable. Longer pages scroll. The 16:9 display was looked at again with the published APK |
| Import of the Prism Gallery pack through Android's file picker | Installed and in use at once |
| Export of a profile through the file picker | The file has the right content |
| Import of a profile through the file picker | The right one counts at once. A pack and the profile of another game are refused with a reason |
| Same size on both panels | Rulers on both panels. Save keeps the change, Cancel does not, and Reset clears it |
| Video settings from the Graphics tab, then Back | The menu is still open on the same row |
| Rewind from the States tab | The moments are listed, and one can be chosen. Without a moment there is a short message |
| Another game from the Games tab | Asks "Stop and play?", then the other game runs |
| A cheat in the Cheats tab | It is switched with one tap and is still on after the menu was closed |
| Update over the published update 1 | A state and a profile that were made there show up in the new menu |
| Library | Same cards as before, in the new colors |
| The five older scenes, in software and at 4× | Identical to Milestone 4 in ten captures |
| Panels, One and then Both | The second panel stayed unused, because the app forgot which one is the upper. Fixed, and the test covers it |
| Crashes | One while building, in the Graphics tab. It is fixed, and the test opens this tab |

### Sound after a new volume

The builds of Milestone 5 and its update 1 have a fault that was found on the way. After a new volume or a new sound delay during a game, the game is silent until the next pause. Android's list of playing sounds shows it:

| Step | Update 1 | This build |
| --- | --- | --- |
| Game runs | started | started |
| New volume, back in the game | **idle, silent** | started, a new stream |
| Volume 0, back in the game | | no stream |
| From 0 to 45 %, back in the game | | started, a new stream |

### Not tested

- The menu over the DS's own firmware menu, because there is no firmware dump here. It has five tabs.
- RetroAchievements and hardcore mode in the new menu. Part 2 was [tried with a stand-in for the server](#retroachievements) later.
- The microphone choice "This device".

### Thor verification

On 2026-12-26 the owner ran the pre-release on their AYN Thor and reported that every check they were asked for passed:

| Check | Owner's result |
| --- | --- |
| **L3** opens the menu on the lower panel, the game stays visible on the upper one, the text is big enough and nothing is cut off | Passed |
| L1, R1, A and B do what the line at the bottom says, and one press of the cross moves one step | Passed |
| Touch: tabs, switches, the volume slider and the X | Passed |
| A state brings the game back to the same spot | Passed |
| The game still has sound after a new volume | Passed |
| A new 3D resolution and Widescreen show on the upper panel while the menu is open | Passed |
| Sleep and wake with the menu open | Passed |

They supplied no captures or measurements. The sides in Phantom Hourglass were part of the same run, see [update 1](#thor-verification-4). This was the longer list from before. The picture for the stylus stick and old profiles after the update were not asked about one by one:

1. The update installs over the previous build, and profiles, states and saves are still there.
2. **L3** opens the menu on the lower panel, and the game stays visible on the upper one. The text has a good size.
3. L1 and R1, the cross, the left stick, A and B do what the line at the bottom says. One press moves one step.
4. Touch: tabs, switches, pills, the volume slider and the X.
5. Graphics: change the 3D resolution and a filter, and Widescreen in Display. The upper panel shows it while the menu is open.
6. Sound: a new volume counts, and the game still has sound after the menu is closed.
7. States: save to a slot, load it, delete it.
8. Controls: with Left stick on Stylus, the dot in the small picture follows the stick.
9. Sleep and wake with the menu open.

## Milestone 6, part 2 · a game goes on where it was left

App code [65cf159e](https://github.com/aquabender/dsEmuRemastered/commit/65cf159e), step 4 of [Milestone 6](MILESTONE-6.md#continue-where-you-left-off). APK SHA-256 `de384631897563a58315c4e7ce120a7da09015eea8128e1a7a3e9884fc4f8541`, same signer as before. Both files in the [published pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-2-debug) were read back from their public links and match the tested files. **Everything here comes from the simulator, except for the [last section](#thor-verification-6).**

### Automated checks

- The app builds for arm64-v8a, armeabi-v7a and x86_64. All 59 JVM tests and all eight instrumentation tests passed.
- The older checks passed again: 139 and 25,682 native ones for widescreen, ten of `tools/widescreen/scene_test.py` and 46 of `tools/menu/menu_test.py`.
- `tools/states/test_states.py` is new. It gives the code that compares a state with the loaded game made-up files: other games, other save memory, other versions of the format, a GBA slot, cut and damaged files. All 86 checks passed. Of 20,000 files with random damage, none made it hang or read past the end.
- `tools/states/resume_test.py` is new. It leaves a test scene in every way there is, starts it again and looks at the picture, the sound, the files and Android's crash log. All 58 checks passed, once with the saves in the app's own folder and once with the saves next to the games.

| Part | Checks | What it does |
| --- | ---: | --- |
| leave | 14 | Stop, Home, sleep, swiping the app away, another game, Android closing the app in the background |
| save | 9 | A save file with a new date, a save file with other content, both answers to the question, and Back |
| write | 6 | A save right before the app is gone, an empty save file, the question with a pad |
| broken | 12 | A cut file, an empty one, one of another game, an app that ended right after the start, the switch |
| timing | 9 | Home right after Stop, a game that loads in the background, the menu button during the start, a game that switches the DS off nine times |
| launcher | 8 | A launcher that clears the app before it starts a game, the same game again, several starts in a row |

To see whether the test notices a mistake, it also ran against builds that each lacked one safeguard. It noticed seven of eight. The other one, closing the activity while a place is still being saved, only shows with slow storage. That was made slower by hand, and then the difference was visible.

### Tried by hand

| Check | Result |
| --- | --- |
| Update over the published part 1 | No file of the app changes. A state from before is there and loads. The first start is a new one, without a question |
| The panel sizes of the Thor, 1920×1080 above and 1240×1080 below | Stop, Home and back, sleep, swiping away, going on, the question and the card in the States tab all work. The game keeps its sound |
| Library with two panels | The second panel shows when the game was left |
| Phantom Hourglass, the owner's copy | Left in the intro, it goes on in the same scene. With a save file that is newer than the place the app asks, and after that it does not ask again |
| Slow storage, saving made 1.5 seconds longer | leave, timing and launcher passed |

### RetroAchievements

The APK above ran in the simulator against a small stand-in for the RetroAchievements server on this PC. The account and the achievements were made up, and the app never reached the real service.

| Check | Result |
| --- | --- |
| Signing in on the settings page | Works |
| Prism Isle with Wide 3D | The picture is wide, the achievement unlocks, and the progress display counts. With two panels the message is on the upper one |
| Prism Road with its 16:9 patch | The achievement unlocks |
| Leaving with Stop and going on | What was unlocked stays unlocked, and the rest can still be unlocked. A half-finished counter inside an achievement starts again |
| Hardcore mode | The unlock is sent as a hardcore one. The picture stays 4:3 and the menu says why. The States tab offers no loading, and the saved place is neither used nor changed |
| Achievement list, opened and closed with the pad | Works, and the game goes on afterwards |
| Starting a game while the server cannot be reached | The game runs, and a message says that the achievements could not be loaded |
| Phantom Hourglass, the owner's copy | Its fingerprint is in the public list of known games, which this PC read from RetroAchievements. The game was not played with achievements |

Two things have to change:

- The app calls itself `melonDS-android/2.0.1-gh` there, like the app it comes from. The [rules](https://docs.retroachievements.org/general/hardcore-compliance-requirements) want a name of its own from every app.
- Hardcore mode needs an approval, and a new fork can ask for it six months after its first release at the earliest. Until then, hardcore unlocks from this app [break the rules](https://docs.retroachievements.org/guidelines/users/global-leaderboard-and-achievement-hunting-rules) and can get an account taken off the leaderboard. The switch is off by default, but it is there.

### Time

Six runs each on this PC. They say nothing about the Thor.

| | With the feature | Switched off |
| --- | ---: | ---: |
| Stop, until the game is closed | 245 to 458 ms | 179 to 324 ms |
| Start, while the app is still open, until the game runs | 641 to 773 ms | 368 to 437 ms |

A place takes 19 to 20 MB for each game.

The checks with Phantom Hourglass and with slow storage used earlier builds of this part. Everything else in this section comes from the APK above.

### Faults of the published builds that are fixed

| Fault | Part 1 | This build |
| --- | --- | --- |
| Save, then swipe the app away within a second | **The save is lost,** 2 of 2 | It is there, 2 of 2 |
| Another launcher clears the app and starts a second game | **Crash** | The first game is saved and closed, then the second one runs |
| A game switches the DS off | **Black screen** in 6 of 34 tries | The game closes in 77 of 77 tries |

The last fault is older than this project. The emulator sent the type and the data of a message one after the other, and the app dropped the message if it looked in between. Vibration and achievements use the same way.

### Not tested

- DSi mode, where the feature stays off. It needs a dump of the system.
- RetroAchievements with a real account or with a commercial game.
- A save folder on a real memory card or with a cloud service.
- A place from another version of the emulator core. There is only one so far.

### Thor verification

The owner tried this on their Thor on 2026-12-27, with the build of [update 2](#milestone-5-update-2--animal-crossing), which contains it. Everything was good except for one start: "I opened zelda phantom hourglass and it says could not be continued from where I left off but then I closed and reopened it and it worked from where I had just closed it, the save state worked though." [Update 3](#milestone-5-update-3--a-lost-place-and-missing-trees) fixes that. No measurements were reported.

These were the checks:

1. The update installs over the previous build, and saves, states and settings are still there.
2. Play one of your own games, press **L3** and **Stop**, and open it again. It goes on at the same spot, with sound.
3. Leave a game with Home and come back. Then swipe the app away and open the game again.
4. Let the Thor sleep during a game and wake it.
5. Save inside a game and swipe the app away right after that. The next start asks nothing, and the save is there.
6. **Reset** in the Games tab starts from the beginning.
7. If you start games from another launcher, start a second game from there while the first one is still open.
8. Does stopping or starting a game feel slow?

## Milestone 5, update 2 · Animal Crossing

App code [7948412d](https://github.com/aquabender/dsEmuRemastered/commit/7948412d). The owner asked for tests of Wide 3D with more games that have no patch, and supplied their own copy of Animal Crossing: Wild World, USA version, code ADME, revision 1, header checksum 5744. The game, its saves and states and all pictures from it stay outside of the repository. APK SHA-256 `7ea8711026d064712093105139a6e3fa8b959e57bcc1f222585188a4ca4245ff`, same signer as before. All three files in the [published pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-update-2-debug) were read back from the public links, and their hashes match. **Everything here comes from the simulator, except for the [last section](#thor-verification-7).** [Milestone 5](MILESTONE-5.md#update-2) lists the four faults and the fixes.

### Automated checks

- The app builds for arm64-v8a, armeabi-v7a and x86_64. All 59 JVM tests and all eight instrumentation tests passed. No Kotlin code and no shader has changed since part 2 of Milestone 6.
- `tools/widescreen/test_widescreen.py` now runs 90,750 checks of the wide view. New are menus that leave one column of the world, circles in 30 combinations of size and place, a circle between the bars of a film scene, text boxes of 56 widths on such a bar, and dark scenes. All passed, and so did the 139 checks of the patch runner.
- `tools/widescreen/scene_test.py` has six new checks with the pockets, the closing circle and the dark room of [Prism Isle](../tools/panel-test/README.md#prism-isle). All 16 passed. The published part 2 of Milestone 6 fails exactly these six.
- The other checks passed again: 86 of `tools/states/test_states.py`, 46 of `tools/menu/menu_test.py`, and 58 of `tools/states/resume_test.py` for each of two save folders.
- Isle.nds has SHA-256 `e32dff802e57622707fb76829a30e1e87d2bf1e4614460e7d86990bd3a5f78bb`. The other test scenes have not changed.

### Animal Crossing in the simulator

Twinleaf33 (x86_64) with `-gpu host`, OpenGL ES 3.1, 3D at 4×. Both LCDs were on one display of 1920×1080 pixels, with the touch LCD on top. The game was played from its first start to a saved game, on a winter night and on the next day. Then the saved town was started again on a day in June. A recorder saved every finished picture at doors and menus. It is not in the app.

| Place | Result |
| --- | --- |
| Title scene and arrival in the taxi | The world goes on at both sides. In the taxi there is a thin black wedge at the far right, because the game has no car there |
| Town at night and by day: shops, gate, river, bridge, pond, cliff, beach and sea, with a neighbor walking by | Right. Sometimes a single small tree at the horizon appears or vanishes beside the LCD, because the game leaves it out there |
| Seven times of day from dawn to night, June, morning mist | Light, sky and mist are the same at the sides |
| Rain in the title scene | The world is right. Raindrops and snowflakes are 2D, so they stay on the LCD |
| Town hall, gate house, tailor's shop, Nook's shop, museum | Right, also the dark observatory |
| The player's house with its free camera, and the attic | Right. The bright wedge of the wall is gone |
| Doors | The circle goes on beside the LCD in its shape, closing and opening. While it just touches the old border, its edge is a little straight there |
| Map and pockets | The sides turn black in the same picture in which the menu covers the LCD |
| Text boxes and choices | They end on the LCD, and the world goes on beside them |
| Logos and the keyboard for the name | 4:3 with black sides |
| Saving in bed or with Start, a fresh start and "Continue" | The save file is written, and the title scene shows the own town |
| Home and back, fast forward, a state saved and loaded | All work with Wide 3D |

29 saved places, 20 at night and 9 by day, were looked at side by side with the software renderer, which draws like a DS. What is on the LCD matches in all of them. Six places were also right with 3D at 1×.

### Phantom Hourglass again

| Check | Result |
| --- | --- |
| 31 saved places from the start of the game to the mountain cave, beside the published build | All right. The shadows of Link and the fairy are there where they were missing, and the dark edges of caves fade evenly |
| Four of these places beside the software renderer | They match |
| Doors of a house and of a cave, the map and the menu bar, picture by picture | Right, as in the published build. The circle at the house goes on beside the LCD in both |

### Search for flicker

An earlier build of this update took the text box on the black bar of a film scene in Phantom Hourglass for a circle, and the sides flickered with its blinking arrow. Single pictures had not shown that. The build was never published, and 7948412d fixes the fault. After that a build with a log reported every change at the sides, picture by picture. The log is not in the app. With the old rule it shows the fault at once.

| What was played | Pictures | Changes at the sides |
| --- | ---: | --- |
| 31 saved places in each of the two games, two to three seconds each | 10,200 | None after a place is loaded |
| The film at the start of Phantom Hourglass, with all its text boxes and cuts | 2,700 | None |
| Walks through the town in Animal Crossing by day and by night, and in the museum | 4,140 | None outside. At the door in the museum the circle closes and opens in clean steps |
| Map, pockets, the question after Start and two talks in Animal Crossing | 3,600 | One when a menu opens and one when it closes |
| Walking, map, menu bar and a lost fight in Phantom Hourglass | 2,700 | One for each |

### Older features

| Check | Result |
| --- | --- |
| Gallery, Horizon, Isle, Prism and Road with 3D at 4× and widescreen off | Identical to the published build, pixel by pixel |
| Panel Test | Only its running frame counter differs |
| Crashes | None in any run |

### Pacing

Animal Crossing in front of the player's house at night, 3D at 4×, eight seconds per run, both builds in turn. These are presentation intervals on the main display in milliseconds.

| Run | Mean | p95 | CPU ms per second |
| --- | ---: | ---: | ---: |
| Published build, Wide 3D | 16.73, 16.67, 16.66 | 18.75, 18.54, 18.90 | 718, 701, 699 |
| Update 2, Wide 3D | 16.74, 16.70, 16.70 | 18.35, 19.00, 19.17 | 717, 706, 740 |
| Published build, 4:3 | 16.67, 16.66 | 18.92, 18.87 | 634, 629 |
| Update 2, 4:3 | 16.67, 16.67 | 18.76, 18.91 | 624, 670 |

All runs held 60 frames per second, and the update is not slower. Earlier runs on the same day averaged 18.5 to 21.4 ms with both builds, also at 4:3. During some of them the PC was busy with other work. This PC's GPU does the drawing here, so the numbers do not predict the Thor.

### Not tested

- The houses of the neighbors and the café from the inside, the rooms with insects and paintings, walks in rain or snowfall, letters, tools and fishing.
- Spring and autumn, events, more than one player and online play.
- Other versions of the game.

### Thor verification

The owner tried this build on their Thor on 2026-12-27, with the list below. They named two faults, both in Phantom Hourglass, and wrote "Everything else is good". No measurements were reported.

- The first start of the game said that it could not go on. The second start did, and loading a state worked.
- "Bushes and trees still kinda disappear when I go to certain positions in zelda phantom hourglass."

[Update 3](#milestone-5-update-3--a-lost-place-and-missing-trees) fixes both. Checks 8 to 11 belong to [part 2 of Milestone 6](#milestone-6-part-2--a-game-goes-on-where-it-was-left).

Animal Crossing, with **Display → Widescreen → Wide 3D** and the touch picture on the upper screen, which **R3** does:

1. Walk through the town. The world goes on at both sides. Nothing is cut at the old border, and nothing flickers there.
2. Go through doors. The circle closes and opens over the whole width.
3. Open the map and the pockets. The sides turn black without a flash.
4. Tap the yellow camera button in the player's house and turn the room. There are no bright stripes on the walls.
5. Places that were not seen here: the houses of the neighbors, walks in the rain and fishing.

Phantom Hourglass:

6. Link always has his shadow. Doors and film scenes do not flicker.

Any game:

7. Does it run at full speed at the 3D resolution the owner likes?
8. Press **L3**, then **Stop**, and open the game again. Is it at the same spot, with sound?
9. The same with Home, with sleep, and by swiping the app away.
10. Save inside a game and swipe the app away right after that. The next start should ask nothing, and the save should be there.
11. Does **Reset** in the Games tab start the game from the beginning?

## Milestone 5, update 3 · a lost place and missing trees

App code [3ac0ad51](https://github.com/aquabender/dsEmuRemastered/commit/3ac0ad51). The owner reported two faults with Phantom Hourglass from their Thor, see the end of [update 2](#milestone-5-update-2--animal-crossing). The reasons and the fixes are in [Milestone 5](MILESTONE-5.md#update-3) for the trees and in [Milestone 6](MILESTONE-6.md#continue-where-you-left-off) for the start that could not go on. APK SHA-256 `6475d2ddc37c497f4bdc18946ccd1a701d1ff5d8b0d4ddd85d9d0325210438d6`, same signer as before. All three files in the [published pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-update-3-debug) were read back from the public links, and their hashes match. Everything in this section comes from the simulator, except for the [report from the Thor](#thor-verification-8).

### Automated checks

- The app builds for arm64-v8a, armeabi-v7a and x86_64. All 62 JVM tests and all 15 instrumentation tests passed. New are three tests of the list for Wide 3D and seven of the storage for the place of a game. No shader has changed.
- `tools/widescreen/test_widescreen.py` runs 145 checks of the patch runner, six more than before, and the 90,750 of the wide view. All passed, and so did the 86 of `tools/states/test_states.py`.
- `tools/widescreen/scene_test.py` has three new checks. Prism Isle can now leave out what lies beside the LCD with a limit of its own, and the app has that limit on its list. All 19 passed. The published update 2 fails one of them.
- All 46 checks of `tools/menu/menu_test.py` passed.
- `tools/states/resume_test.py` now has 70 checks. All passed, once with the saves in the app's own folder and once with the saves next to the games. New are the parts `crash` with 11 checks and `kill` with three, which end the app in the first seconds and at twelve moments while it saves. The part `broken` now also puts a folder in the way of the file.
- Isle.nds has SHA-256 `dabf19e43110a0bf44f93a33f0249d957220aac8cd0ec97ba3329e905fb35a3e`. The other test scenes have not changed.
- The native checks and the comparisons of both games below were made with the build before this one, from 324f176c, and with builds of the same code that also write a log. Its native part, assets and resources are byte-identical to this build. Since then only Kotlin code that saves the place of a game has changed.

### The place of a game

The message on the Thor means that the app found a place it could not use, or that it did not trust it. The simulator shows two ways to get there with update 2. Which one it was on the Thor cannot be told from here.

| Check | Published update 2 | This build |
| --- | --- | --- |
| The app is ended while it saves, at six moments from 0.05 to 0.075 seconds after Home, twice each, Prism Gallery | **The place is lost** five times. The file has 0 or 765,952 bytes instead of 19 million | None is lost, also not at six more moments up to 0.115 seconds. At one of them the file in the folder of the states was cut off, and the game went on from the app's own copy |
| The same at twelve moments from 0 to 0.6 seconds | None is lost. The simulator writes the file in a few hundredths of a second, so only few moments hit it. With slower storage it would be more | None is lost. The place before counts for about the first 0.1 seconds, then the new one |
| The app is ended at nine moments from 0 to 0.5 seconds after Home, the owner's copy of Phantom Hourglass | Not repeated | It goes on each time |
| The app is ended within three seconds after a game went on, without a crash | **The next start refuses the place** and says that it could not go on | The next start goes on |
| The app crashes within these three seconds | The next start begins from the start of the game, with the same message | The app asks: Continue or Start over |
| The folder of the states does not take the file | The next start begins from the start of the game | The app keeps it in its own storage, goes on from there and delivers it the next time |
| Test builds with a slow folder of the states | Not tested | With 1.5 seconds more, all 55 checks of the parts `leave`, `timing`, `launcher`, `broken`, `crash` and `kill` passed. With 6.5 seconds more, a game that was opened again at once went on five times out of five |

- Stopping a game takes as long as before, six runs each on this PC: 228 to 346 ms with update 2, 193 to 343 ms with this one and 243 to 334 ms with the folder that takes 1.5 seconds longer.
- An update of the app while a game is open is not the reason. After three ways of doing that, from part 2 of Milestone 6 to update 2, Phantom Hourglass went on.
- A place that an older build has cut off stays damaged. So the message can come up one more time after this update.

### Trees and bushes in Phantom Hourglass

A build with a recorder wrote down every polygon the game sends. It is not in the app.

| Check | Result |
| --- | --- |
| Four walks, 840 pictures | With the game's own limits, trees, bushes and an animal came and went beside the LCD in three of them. With the moved limits nothing did, except where the game changes to another part of the island. The picture is black there |
| Eight more places | The same |
| 30 saved places | At most 1,015 of the 2,048 polygons of the DS. None was lost |
| Pace in five places, 240 pictures each | The same as before. The game draws a new picture every two or three frames of the DS, also without Wide 3D |
| Wide 3D switched off and on again in the running game | The game sends 694 to 701 polygons, then 635 to 637, then 695 to 699 |
| Bushes cut with the sword, then a walk until they are out of the picture and back | They stay cut |
| The first film with all its cuts, 110 pictures | Nothing at the sides that should not be there, apart from one thing that update 2 shows too: in the dream at the end, a thin stripe of sky stands at the far left and right |
| A saved state | It holds the game's own numbers |

### Both games again

| Check | Result |
| --- | --- |
| Animal Crossing, 28 saved places beside update 2 | The same, apart from things that move |
| Phantom Hourglass, 61 saved places beside update 2 | The LCD picture is the same, apart from things that move. The sides differ only where the game now sends more |
| A log of every change at the sides, 92 saved places in both games | One change when a place is loaded, none after it, except for the bars of a film scene that slide in |
| The same log during walks at eight places and through the first film | In 3,720 pictures of walks and 9,600 of the film, the bars of three film scenes slide in. Nothing else changes |

### Older features

| Check | Result |
| --- | --- |
| Gallery, Horizon, Isle, Prism and Road with 3D at 4× and widescreen off | Identical to update 2, pixel by pixel |
| Panel Test | Only its running frame counter differs |
| Crashes | None, apart from those that the test makes on purpose |

### Not tested

- Other islands, the Temple of the Ocean King and the sea in Phantom Hourglass. The sea has a way of drawing of its own, and its limits have not been looked for.
- The European and the Japanese version. They have no line in the list, so they work as before.
- A crash on Android 10 or older, where the app cannot tell it from being ended.

### Thor verification

Passed. On 2026-12-28 the owner wrote from their Thor: "the fixes are fine and the tests for the latest release are fine". They supplied no measurements and did not say which places they visited. These were the checks:

1. Phantom Hourglass with Wide 3D: walk past trees and bushes, above all at the places where they vanished before.
2. Leave a game with Home, with Stop, with sleep and by swiping the app away, and open it again, several times. It goes on each time.
3. Does the game still run at full speed?
4. On other islands, in the Temple of the Ocean King or out at sea: is anything missing at the sides?

## Milestone 6, part 3 · the library

App code [12eee9b9](https://github.com/aquabender/dsEmuRemastered/commit/12eee9b9), step 5 of [Milestone 6](MILESTONE-6.md#library). APK SHA-256 `56d857ffda227073c7b73b9e536a2fbf726541f4a7bee910efe1e2aeef7652a6`, same signer as before. Both files in the [published pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-3-debug) were read back from the public links, and their hashes match. Everything in this section comes from the simulator, except for the [report from the Thor](#thor-verification-9).

### Automated checks

- The app builds for arm64-v8a, armeabi-v7a and x86_64. All 63 JVM tests and all 15 instrumentation tests passed. The native libraries, shaders and assets are byte-identical to the published update 3, and the permissions are the same.
- The older checks passed again: 19 of `tools/widescreen/scene_test.py`, 46 of `tools/menu/menu_test.py` and 70 of `tools/states/resume_test.py`, the last ones with the saves in the app's own folder and next to the games.
- With widescreen off, all six test scenes are identical to update 3, pixel by pixel.
- Four checks of `menu_test.py` failed at first. The Games tab has a card for each of the last games, and Reset and Stop are below them. Until now only starts from the library counted, and now every start does, so there were two rows of cards and the test pressed the wrong place. The tests start without other games now.
- One check of `menu_test.py` had never tested what it says. It is about a pad that reports its cross twice, and Android dropped the second report of the made-up pad. With another model both arrive, and the check still passes.
- `tools/menu/library_test.py` is new. It uses the library with keys, a finger and made-up gamepads, and looks at the texts, the picture, the files and what the game does afterwards. All 92 checks passed.

| Part | Checks | What it does |
| --- | ---: | --- |
| cards | 9 | Facts on the cards, the way of the pad, Play with A and with a finger, the way back from a game |
| pad | 8 | Opens and closes the tabs in every way. The pad comes back to the chosen card |
| sorting | 3 | By the last time played, the same turned around, and the way to it with the pad |
| many | 4 | 61 more games: a held cross, once as an axis and once as buttons, a new order, and games whose files are gone |
| names | 10 | Rename, search, console, microphone and GBA slot |
| tabs | 17 | All nine tabs. The game then starts with everything that was chosen |
| places | 6 | The place where a game was left, Start over, and the switch for it |
| once | 2 | Start over counts for one start only, also when Android ends the app and brings it back |
| states | 8 | Starts from a state, asks before it replaces a save file, and comes back from a damaged state |
| packs | 4 | An import while Android ends the app, a pack of another game, deleting a pack |
| profiles | 3 | Export and import, also while Android ends the app |
| panels | 11 | The tabs on the lower panel, a panel that goes away and comes back, sleep |
| touch | 7 | A finger on both panels |

### Tried by hand

| Check | Result |
| --- | --- |
| Light and dark look at 1920×1080, on panels like those of the Thor, and at a width of 400 dp | Nothing is cut off. A long name takes two lines and then ends with "…" |
| 127 games, renamed copies of a test scene | All are there right after the start, with the right facts on each card |
| A game whose file is gone | Its tabs say that the file cannot be read. Play leads to a message and back. Refresh takes the card away |
| No folder of games yet | The pad starts on the button, and that opens Android's folder picker |
| Achievements in the Game tab | The page opens, and Back leads to the same tab. Without an account it only offers to sign in |
| Android's list for a new shortcut | As before |
| Update over update 3 of Milestone 5, after filling it with a name, a microphone and a GBA slot choice, an order, a volume, a profile, a state and a place | Everything is still there, and all 32 files are unchanged. The game goes on with the same picture |
| Animal Crossing, from the owner's own copy | The card and the tabs show the right name, maker, size and version |
| Phantom Hourglass, from the owner's own copy | The card and the tabs show the right name and version. It starts from its card, goes on where it was left, and Stop leads back to the card |

The last three rows were tried on the final build, and the others on earlier builds of this step.

### Faults that this work showed

These were in the new code only and never in a release. All are fixed:

- A held cross lost its card in a long library. Android lays the grid out again when a card gets its texts, and drops cards that are out of sight. The pad was on one of them.
- After the tabs were closed with the pad, Android put it on the first card. A then started the wrong game.
- A did nothing after a finger on the buttons at the top.
- The button or card with the pad turned gray on Android 12 and newer.

These are older, and the builds before this one have them. They are fixed too:

| Fault | How it shows |
| --- | --- |
| Sorting by **Recently played** contradicts itself for games that were never played | The same comparison was tried on the PC with 2,000 made-up lists of each size. In one direction up to 32 of them, 1.6 percent, ended with an error that would close the app. That needs 32 games or more. Nearly every list with such games also changed its order when it was sorted once more |
| The direction of the order was stored wrongly | After a restart the games were in the other direction |
| **Refresh ROM list** kept games whose files are gone | Their cards stayed, and starting one led to an error |
| The search took accents literally | "Pokemon" did not find "Pokémon" |
| The list of games was emptied before it was written again | It has the names and settings of all games. If Android had ended the app in between, all of them would have been lost. A test found the empty file. Now the old list stays until the new one is complete |

### Not tested

- The list of achievements with a real account.
- Games on a real memory card, and a library with hundreds of real games.
- The library over Android's split screen, and with a keyboard or a mouse.

### Thor verification

Passed. On 2026-12-28 the owner wrote from their Thor: "the fixes are fine and the tests for the latest release are fine". They supplied no measurements. These were the checks:

1. The update installs over the previous build. Names, settings, states and saves are still there.
2. Walk through the cards with the cross, also with the cross held down. The lower panel shows the tabs of the chosen game.
3. Press **A** on a card. The game goes on where it was left. **Stop** leads back to the same card.
4. Press **L1** or **R1**, change something in the **Display** or **Graphics** tab, press **B** and start the game. The change is there.
5. **Game → Start over** starts from the beginning, and **States** starts from a state.
6. Use the tabs on the lower panel with a finger.
7. Is the text on the cards and in the tabs large enough, and does scrolling feel smooth?
8. Does the first look at a large game's tabs take long?

## Milestone 6, part 4 · one panel

App code [870f45bd](https://github.com/aquabender/dsEmuRemastered/commit/870f45bd), step 6 of [Milestone 6](MILESTONE-6.md#one-panel). APK SHA-256 `ecd3da81b19344ed50a8fd054f548e965b811e7516a46c703b0f528d11f55087`, same signer as before. Both files in the [published pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-4-debug) were read back from the public links, and their hashes match. Everything in this section comes from the simulator. On their Thor, the owner found a crash, see [the end of this section](#thor-verification-10).

### Automated checks

- The app builds for arm64-v8a, armeabi-v7a and x86_64. All 74 JVM tests and all 16 instrumentation tests passed. The native libraries and the assets are byte-identical to the published library build, and the permissions are the same.
- The older checks passed again: 19 of `tools/widescreen/scene_test.py`, 46 of `tools/menu/menu_test.py`, 92 of `tools/menu/library_test.py` and 70 of `tools/states/resume_test.py`, the last ones with the saves in the app's own folder and next to the games. The Display tab has new rows and the menu only takes half of the panel, so some places in the first two menu tests had to change. `scene_test.py` now sets the arrangement of the screens itself. Before, five of its checks failed if a gap between the screens was left over from something else.
- **Who does not touch the new settings sees no difference.** 15 views of the test scenes were compared with the library build pixel by pixel, once with both screens on one panel and once with two panels like those of the Thor. They have different filters and resolutions, all kinds of widescreen, and the screens in both orders. 14 are identical in both cases. The last one is the panel test, and it only differs in its white dot, which always moves.
- `tools/menu/one_panel_test.py` is new. It plays the panel test, looks for its colors in the picture, and uses keys, a finger and made-up gamepads. All 94 checks passed.

| Part | Checks | What it does |
| --- | ---: | --- |
| places | 7 | Where two screens of the same size are: stacked, with a gap, with the touch screen above, side by side, and turned by 90°, 180° and 270° |
| corners | 7 | One large screen: the small one in its three sizes, in two corners and switched off, the touch screen as the large one, and both turned by 270° |
| touch | 9 | A pen on the touch screen in nine arrangements. The mark in the game has to be below the finger |
| edges | 4 | A finger on the small top screen reaches the touch screen below it. The outermost pixels count if the pictures are upside down. A line that leaves the small touch screen ends at its edge |
| cross | 4 | The cross moves things to where it points on the panel, for every turn |
| swap | 4 | R3 in four arrangements, and the pen after it |
| sticks | 4 | The sticks for the stylus and for the cursor, with pictures turned by 90° and 270° |
| menu | 16 | The menu beside the game, with the pad and a finger. Every choice is visible at once and still there after a restart |
| look | 7 | Hold Y or a finger for the full size |
| speed | 3 | The speed display goes away with the menu and comes back after it |
| away | 6 | The open menu after sleep, after a visit to the home screen and when the panel gets another size |
| wide | 8 | Wide 3D in six arrangements, a finger on the picture beside a turned screen, and the small screen, which keeps its own size |
| upright | 8 | A panel that stands upright, and one of 1240×1080 like the lower one of the Thor |
| both | 4 | With two panels nothing of this counts, and it comes back when one of them goes away |
| library | 3 | The same choices for a game that is not running |

### Tried by hand

The first three rows were tried on earlier builds of this step, the others on the final one.

| Check | Result |
| --- | --- |
| Pictures of Wide 3D in eight arrangements, and of a scene with its own camera and one with a patch in twelve | Nothing is cut off, mixed up or stretched |
| The menu beside the game at 1920×1080, on 1240×1080 with a width of 400 dp, and on an upright 1080×1920 | Nothing is cut off. Long notes take two lines |
| The Games tab with seven played games | Reset and Stop are right below the running game |
| The preview of the stylus stick, upright and turned by 90° and 270° | It points to where the stick points |
| The note of Wide 3D while the 3D world is on the small screen | "Wide 3D needs the large screen. R3 swaps the pictures" |
| Install over the published library build, with a game left in the middle | It goes on where it was left. Its profile, state and save file and the settings of the panels are the same |
| Animal Crossing and Phantom Hourglass, from the owner's own copies | With one large screen, side by side, turned by 270° and beside the menu, all with Wide 3D, everything is in its place. One saved place of each game was tried |

### Faults that this work showed

These were in the new code only and never in a release. All are fixed:

- With turned pictures, the small screen went to another corner than the chosen one.
- The outermost line of pixels of a turned touch screen did not react.
- The names of the rows, such as Upper screen, did not follow the turn. Neither did the preview of the stick for the stylus.
- The speed display stayed in its corner while the menu was open, in the empty space beside the game.

One is older, and the builds before this one have it. **Average fingers** in the Controls tab only counted after the screens had been set up again, for example at the next start. Now it counts at once.

### Not tested

- Anything of this on a real device, so also whether the text in the narrower menu is large enough there.
- A display with a cutout or round corners beside the open menu.
- Other commercial games on one panel.

### Thor verification

Failed at check 8. On 2026-12-28 the owner wrote: "trying to swap back to both panels after selecting one crashes the game, when touching the small screen on one large, it focuses the big screen and moves my character, i dont know if this is intended." [Update 1](#milestone-6-part-4-update-1--from-one-panel-back-to-both) is about both. They wrote nothing about the other checks, so those are open. These were the checks:

1. Install the update. With both panels, is everything as it was?
2. In a game, open **L3 → Display → Panels → One**. Both screens are on one panel, and the menu takes half of it. If a panel is too small for that, the menu covers the game as before. Is the text large enough?
3. Try **Screens**, **Small screen**, **Corner** and **Gap**. Every change should be visible at once beside the menu.
4. With **One large**, tap and draw on the small touch screen, and then on the large one after **R3**. Does the pen hit the right place?
5. In the menu, hold **Y**, and then a finger on the picture. The game is in its full size as long as you hold it.
6. Set **Turn** to 270° with **Stacked**. The cross and the pen should follow the turned pictures. If you have a game that is held like a book, try it with that.
7. Turn on **Wide 3D** with **One large** and with **Side by side**.
8. Set **Panels** back to **Both**. Is everything as before?

## Milestone 6, part 4, update 1 · from one panel back to both

App code [f560f808](https://github.com/aquabender/dsEmuRemastered/commit/f560f808). APK SHA-256 `1820351089f4eef300f142d05f3646af7f5843738c4e8526fe87a89b8e923430`, same signer as before. Both files in the [published pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-4-update-1-debug) were read back from the public links, and their hashes match. The checks in this section come from the simulator. The report from the Thor is [at its end](#thor-verification-11).

### What the owner reported

- **By itself, the crash never happened in the simulator.** It was tried with a finger and with the pad, in every arrangement of the screens, many times quickly in a row, with a second display that has its own home screen, with panels that the app finds by their names as on a Thor, and in Phantom Hourglass the way the owner described it. Only the text from the Thor showed [the cause](#the-cause).
- **Two faults at exactly this place were found without that text.** Part 4 has both, and both are fixed. They are the first two rows of the table. The second one ended the app on the Thor.
- **The touch is intended, and it stays.** The top screen of a DS cannot feel a touch. So a finger on its small picture reaches the touch screen below it.

| Fault of the published build | How it shows | With the fix |
| --- | --- | --- |
| The thread that draws kept the window of the second panel after Android had taken it away | After every change from both panels to one, Android logs that buffers were freed while in use, and an unknown buffer. What a graphics driver does then is up to the driver | The thread leaves the window first. The log has none of these lines |
| Whoever switched the panels waited for the thread that draws, without a limit | With a debugger that held this thread, Android ended the game after a few seconds, in both directions | The game goes on, and all panels get new pictures afterwards |
| Any error while drawing on a panel ended the whole app | Found by reading the code | The app tries that panel again, and the game goes on. **System → Last problem** says what went wrong |
| The Display tab read the note about Wide 3D before the paused game had drawn again | After a change to one large screen it said that Wide 3D needs the large screen, although it was there | The note follows a moment later |

### The cause

On 2026-12-29 the owner sent what **System → Last crash** says about the end of part 4 on 2026-12-28 at 20:44. The app did not answer any more, so Android ended it.

- **The main thread** was about to add the second panel (`FrameRenderCoordinator.addSurface`) and waited for a lock. The thread that draws held it.
- **The thread that draws** was waiting for the next picture of the game (`FrameQueue::getPresentFrame`). Android names a time limit for that with every picture, and the app passes it on (`ChoreographerVSyncFrameRenderer.kt`). Normally it is a few milliseconds away. This one must have been seconds away at least: only the main thread asks for pictures, at most one request is waiting, and the main thread had stood still for more than five seconds.
- **The menu had paused the game,** so no new picture ended the wait.

**The crash can be repeated now.** While the menu is open, a debugger sets one of these limits to the largest number, and then a finger chooses **Both**. Part 4 hangs, and Android ended it 7.5 seconds after the tap. The main thread stands in the same 13 lines of this project's code as on the Thor, with the same line numbers, and the thread that draws waits in the same function. Update 1 goes on, with about 60 pictures a second on both panels.

Where the Thor's Android takes such a limit from is not known. The simulator never names one by itself. [A public Android 13 for Qualcomm chips](https://github.com/AOSPA/android_frameworks_base/blob/topaz/core/java/android/view/Choreographer.java) does it in two places (`scheduleFrameLocked`): for a picture that it draws right after a touch, and when its scroll optimizer does not wait for the display.

**Update 1 does not rule out the wait itself.** This is what such a limit does there while the menu pauses the game:

| Situation | Normally | With such a limit |
| --- | --- | --- |
| Pictures per second behind the menu | 62 | None until the game goes on |
| Another arrangement of the screens | Shows at once | Shows when the game goes on |
| From one panel to both | 0.1 seconds | 0.1 seconds |
| From both panels to one | 0.1 seconds | 2.1 seconds, and **Last problem** has a note |
| **Games → Stop** | Works | Works, because saving the place draws one more picture |
| **Games → Stop** with **Continue where you left off** switched off | Works | **The app hangs and then crashes.** The thread wakes up in an emulator that is gone (`pthread_mutex_lock called on a destroyed mutex`) |

By the code, the last row also holds in hardcore mode and in DSi mode, because no place is saved there either. [Update 2](#milestone-6-part-4-update-2--the-wait-behind-the-crash) fixes all of that.

### Automated checks

- The app builds for arm64-v8a, armeabi-v7a and x86_64. All 77 JVM tests and all 21 instrumentation tests passed. The native libraries and the assets are byte-identical to part 4, and the permissions are the same.
- Every older check passed on this build: 94 of `tools/menu/one_panel_test.py`, 19 of `tools/widescreen/scene_test.py`, 46 of `tools/menu/menu_test.py`, 92 of `tools/menu/library_test.py` and 70 of `tools/states/resume_test.py`, the last ones with the saves in the app's own folder and next to the games.
- Five of them failed at first. Each time the test was wrong and not the app. The tests are corrected, and their parts passed after that:
  - Three wait for the end of a game. They read the window in front from a list of Android that, for two hours after an app has hung, also has the state from that moment, and the app had been made to hang on purpose shortly before. Android's event log shows that each game had ended within a third of a second. The tests now read only the current state, and they passed with such an old state still in the list.
  - One compares pictures of the lower panel. In the simulator the upper panel shines through there, with its clock, so the check failed when the minute changed.
  - One presses Home as soon as the sound starts. That is about 0.1 seconds before the game begins, and a game that has not begun has no place to save. Part 4 does the same. In 24 tries with each build, nothing was saved before that moment, and the place was saved every time after it.
- 15 views of the test scenes were compared with part 4 pixel by pixel, once with one panel and once with two. 14 are identical in both cases. The last one is the panel test, and it only differs in its white dot, which always moves.

These checks are new:

| Where | Checks | What it does | Published part 4 |
| --- | ---: | --- | --- |
| `one_panel_test.py`, switch | 30 | From both panels to one and back in four arrangements, by finger and with the pad, five times in a row. Both pictures have to be as before, both panels have to get new ones, a finger has to reach the game, and Android's log has to be clean | Fails 9 |
| `one_panel_test.py`, stuck | 5 | The same while a debugger holds the thread that draws. **System → Last problem** has to say later where the thread was | Fails in both directions |
| `one_panel_test.py`, endless | 2 | The crash from the Thor, as described above. Added after the release, because it needed the text from there. Update 2 adds four more | Android ends the app |
| `one_panel_test.py`, wide | 2 more | The note about Wide 3D follows the choice of the large screen | Fails one of the two |
| `menu_test.py`, crash | 7 | Ends the app by an exception, by a crash in native code and by a signal, and reads **System → Last crash** after each | Has no such row |
| `EmulatorSurfaceViewTest` | 5 | A window that goes away, one that is gone already, one that Android refuses at first, and an error while drawing, with the note about it | Not run |
| `CrashReportTest` | 2 | Reads made-up records of a crash in native code and of an app that hangs | Not run |
| `MenuTest` | 1 more | The pad stays on its row when rows above it come or go | Not run, but "switch" fails there |

### Tried by hand

| Check | Result |
| --- | --- |
| Phantom Hourglass and Animal Crossing, from the owner's own copies, from one large screen back to both panels with Wide 3D | Each game goes on, on both panels, and Android's log is clean. One saved place of each game was tried |
| 25 times from both panels to one and back, in 30 seconds | The game goes on. No window or activity stays behind |
| Sleep and wake after such a switch, with both panels and with one | The game comes back on the same panels |
| Install over the published part 4, with a game left in the middle | It goes on where it was left. Its profile and the settings of the panels are the same |
| End part 4 by an exception and by a crash in native code, install this build over it and open **System → Last crash** | It shows the reason of the old crash each time. For an exception that only works until the device is restarted, because it comes from Android's log |
| Hold the main thread with a debugger until Android ends the app | **Last crash** says that the app did not answer any more, and where it stood |
| Open **Last crash** by pad, in a game and in the library, with one panel and with both | The text opens on the upper panel, and the pad reaches both buttons. After a finger, the first press of the cross only shows where it is, as in every dialog of Android |

### Not tested

- **Stop** in hardcore mode and in DSi mode while the thread that draws waits, see [the cause](#the-cause). [Update 2](#milestone-6-part-4-update-2--the-wait-behind-the-crash) takes the reason away.
- Whether the drivers of the Thor's graphics chip mind a window that is gone. The simulator's do not.

### Thor verification

**The crash is gone.** The owner installed update 1 on their Thor and wrote on 2026-12-29: "this was the last crash, its good now though". With that they sent the text about the end of part 4, see [the cause](#the-cause). They did not go through the points one by one. This was the list, and the release notes have it with the same numbers:

1. Start a game with both panels and open **L3 → System**. Is there a row **Last crash** at the end? Please send what it shows. If the device was not restarted since part 4 crashed, it may say why that happened.
2. Switch **Display → Panels** to **One** and back to **Both**. Does the game go on, on both panels? If not, please send **Last problem** or **Last crash** too.
3. Do that a few times, with **One large**, **Stacked** and **Side by side**.
4. Put the device to sleep and wake it up, once with one panel and once with both.

## Milestone 6, part 4, update 2 · the wait behind the crash

App code [5d0aad85](https://github.com/aquabender/dsEmuRemastered/commit/5d0aad85). APK SHA-256 `f4c6b73d6f2cfe1865130bb812b5e9f92c1533663305938acd05382ced74e6f7`, same signer as before. Both files in the [published pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-4-update-2-debug) were read back from the public links, and their hashes match. The checks in this section come from the simulator. The report from the Thor is [at its end](#thor-verification-12).

The text from the owner's Thor showed [the cause of the crash](#the-cause) in part 4: the thread that draws was waiting without an end for the next picture of the paused game. Since update 1 a switch between the panels waits for that thread for two seconds at most, so the app no longer hangs. But the wait itself was still possible. The owner was told what it can still do and answered "Fix it".

| What changed | Where |
| --- | --- |
| The thread that draws waits for two pictures of a DS at most, about 0.03 seconds, whatever Android says. The limits that Android names normally stay as they are | `limitWait` in `FrameRenderCoordinator.kt` |
| The emulator is only freed or replaced when no picture of it is being drawn. Before, **Stop** could free it while that thread was still waiting inside it | `presentMutex` in `MelonDSAndroidJNI.cpp` |
| **Stop** gets its turn after one picture, even if the next one has been asked for already | `presentGate` in the same file |

### One limit that never comes

The part `endless` of `tools/menu/one_panel_test.py` sets one such limit with a debugger while the menu pauses the game. It has six checks now:

| Check | Update 1 | Update 2 |
| --- | --- | --- |
| The paused game behind the menu is still drawn | No, not one picture in a second | Yes |
| Another choice in the menu shows at once | No, only when the game goes on | Yes |
| A finger brings the second panel back, and the app answers | Yes | Yes |
| The second panel goes away without a pause, and **Last problem** stays empty | No, it takes 2.3 seconds, and there is a note | Yes |
| The game goes on, on both panels | Yes | Yes |
| **Games → Stop** with **Continue where you left off** switched off leads to the library | No, the app hangs and then crashes | Yes |

### Every limit never comes

Nobody knows how often the Android of a Thor names such a limit. So a private build, which is not in the repository, passed one on with every single picture (`Long.MAX_VALUE` to `renderFrame` in `ChoreographerVSyncFrameRenderer.onVsync`). One second was counted each time:

| What | Normal limits | Every limit never comes |
| --- | --- | --- |
| Pictures per second while the menu pauses the game | 49 to 55 | 27 to 36 |
| Another choice in the menu | Shows at once | Shows at once |
| From both panels to one | 0.3 seconds | 0.3 seconds |
| Pictures per second while the game runs | 46 to 58 | 41 to 60 |
| **Stop** with **Continue where you left off** switched off, six times | 0.15 to 0.28 seconds | 0.15 to 0.31 seconds |

- **The second lock is a precaution.** Another private build left it out, and **Stop** took 0.13 to 0.28 seconds in six tries there. Without it, how soon **Stop** gets its turn is up to chance.
- **The fix costs no speed.** Update 1 and update 2 were compared twice, in turns, with eight seconds each time. With one panel both showed 58 pictures a second. With both panels update 1 had 44 to 57 on average and update 2 had 49 to 54, depending on what else the PC was doing.

### Automated checks

- The app builds for arm64-v8a, armeabi-v7a and x86_64. All 79 JVM tests and all 21 instrumentation tests passed. Two of the JVM tests are new and check the limit (`LimitWaitTest`). Only four files differ from the APK of update 1: `classes18.dex` and this project's own native library, once for each processor type. The permissions are the same.
- Every older check passed on this build: 131 of `tools/menu/one_panel_test.py`, 19 of `tools/widescreen/scene_test.py`, 53 of `tools/menu/menu_test.py`, 92 of `tools/menu/library_test.py` and 70 of `tools/states/resume_test.py`, the last ones with the saves in the app's own folder and next to the games.
- 15 views of the test scenes were compared with update 1 pixel by pixel, once with one panel and once with two. With one panel all 15 are identical. With two, 14 are, and the last one, the panel test, only differs in its white dot, which always moves. The series with one panel was taken twice, because the simulator refused to write a file in the first one while the PC was very busy.
- Phantom Hourglass and Animal Crossing ran from the owner's own copies, with one saved place each. Both went from one large screen back to both panels with Wide 3D. In both, **Stop** led to the library with **Continue where you left off** switched on and off, and the game went on or started over as it should. This check of Animal Crossing was started twice, because Android once did not tell the script which window was in front.

### Not tested

- How often the Android of a Thor names such a limit. The simulator never does it by itself, so a debugger and a private build did it there.
- **Stop** in hardcore mode and in DSi mode in that moment. By the code it takes the same way as with **Continue where you left off** switched off, and that is tested.

### Thor verification

**All five checks passed.** The owner installed update 2 on their Thor and wrote on 2026-12-29: "They all passed". They supplied no measurements. This was the list, and the release notes have it with the same numbers:

1. Play a game for a few minutes. Is the picture as smooth as before, on both panels?
2. Open the menu with **L3** and change something in **Graphics** by touch, for example a filter. Does every change show behind the menu at once?
3. Switch **Display → Panels** to **One** and back to **Both** a few times by touch. Is it quick, and does the game go on?
4. Save in the game first, because the next step does not keep the place. Then switch **System → Continue where you left off** off, and stop the game from the menu. Does the library come back? Then switch it on again.
5. Look at the end of **L3 → System**. Is there a new **Last problem** or **Last crash**? Then please send the text. The old crash can stay there for a week.

## Milestone 7, part 1 · sharper textures

App code [6ff7fe07](https://github.com/aquabender/dsEmuRemastered/commit/6ff7fe07). The build [with the light](#milestone-7-parts-2-to-4--light) has everything of it. Every number in this section comes from the PC and the simulator. The report from the Thor is [at the end of the next one](#thor-verification-14).

**Graphics → Textures** draws coarse textures again with clean edges, see [the method](MILESTONE-7.md#sharper-textures). These tests are new:

| Test | What it checks | Result |
| --- | --- | --- |
| `tools/textures/test_textures.py <serial>` | The filter and the ends of pictures without a game: all seven texture formats, repeated, mirrored and cut-out pictures, seams, letters, dots, lines, gradients, threads | 2649 of 2649 |
| `tools/textures/scene_test.py <serial>` | The picture on the display with [Prism Studio](../tools/panel-test/README.md#prism-studio): what gets clean, what must not change, moving textures, the menu, a restart, the software renderer and HD packs | 41 of 41 |
| `tools/check_shaders.py` | Every shader that is new or changed, for OpenGL ES 3.1 and 3.2, with the compiler of the NDK. The simulator only has 3.1, and a Thor has 3.2 | 42 of 42 |

### Do the tests notice a fault?

Copies of the code got one fault each, and the native test had to notice it.

| Part | Broken copies | Noticed | The others |
| --- | --- | --- | --- |
| The filter | 28 | 25 | Two draw the very same pictures. One needs a rare mix of holes and patterns |
| The ends of pictures | 41 | 39 | They only cost time or memory |

One copy that slipped through at first led to a real fault. A surface that takes its color from one single spot of a texture got a mix of the texels around it. If some of them were transparent, the surface vanished. In Animal Crossing about a fifth of all surfaces work like that, and an owl had no shoulders. Prism Studio has two plates for it now. The build before the fix fails that check in both styles, and this one passes.

### The owner's games

Both ran in the simulator from the owner's own copies, with Original, Smooth and Sharp, in 12 saved places: villages, houses, a cave, beaches, a shop and a museum. No run crashed. The pictures were compared by eye, and they showed what the own scene had missed:

| What was wrong | Why | Now |
| --- | --- | --- |
| Thin lines of another color at the ends of surfaces | Several pictures side by side on one texture | Gone |
| Fine hard lines in the ground | Ground pieces that belong together do not fit exactly | Gone |
| A gray wedge in a black doorway | One half of a surface only touches the end of its picture with a corner | Gone |
| Missing shoulders of a figure | See above | Gone |

One thing stays: where a game puts two ground pieces with different pictures side by side, the break of the DS can stand out more than before.

### Speed

`python -B tools/textures/speed.py <serial>` measures it with Prism Studio at 4× resolution. The games were measured in the same way:

| What | Original | Smooth | Sharp |
| --- | --- | --- | --- |
| Pictures per second, Prism Studio and five places in the games | 60 | 60 | 60 |
| Processor time per second, Prism Studio, 3 or 4 runs each | 0.42 to 0.52 s | 0.40 to 0.53 s | 0.41 to 0.54 s |
| Processor time per second, Phantom Hourglass, village | 0.72 s | 0.69 to 0.75 s | 0.72 to 0.73 s |
| Processor time per second, Animal Crossing, in front of the house | 0.62 s | 0.66 s | 0.63 s |
| One time work for all new textures of a place, beside the game | None | 0.02 to 0.20 s | 0.04 to 0.43 s |

The differences between the choices are smaller than those between two runs of the same one. The comparison of the surfaces takes about 0.09 ms for a picture with 500 surfaces and 1.7 ms in the worst case, 2048 surfaces in one place. **The graphics chip of the PC draws the pictures here, so none of this predicts the Thor.**

### Everything that worked before

- The app builds for arm64-v8a, armeabi-v7a and x86_64 from 6ff7fe07. APK SHA-256 `ccfda8c731d8f4f015a36162dd2ba0f10c916debfe3ef1bebfb136924fd47c59`, same signer and same permissions as the release before it. The tests used a build for x86_64 alone from the same code. Only its test mark in the manifest differs.
- All 80 JVM tests and all 21 instrumentation tests passed. One JVM test is new.
- Every older check passed on this build with Textures on Original: 137 of `tools/menu/one_panel_test.py`, 19 of `tools/widescreen/scene_test.py`, 54 of `tools/menu/menu_test.py`, 93 of `tools/menu/library_test.py` and 140 of `tools/states/resume_test.py`, the last ones with the saves in the app's own folder and next to the games.
- 15 views of the test scenes were compared with update 2 of Milestone 6, part 4, pixel by pixel, once with one panel and once with two. With two panels all 15 are identical. With one, 14 are, and the last one, the panel test, only differs in its white dot, which always moves.

### Not tested

- Measured speed, heat and battery on the Thor. The owner's report has no numbers.
- Other commercial games than these two.
- Input latency.

### Thor verification

Passed, with the [list for the whole milestone](#thor-verification-14).

## Milestone 7, parts 2 to 4 · light

App code [76d7065b](https://github.com/aquabender/dsEmuRemastered/commit/76d7065b), together with part 1. Both files in the [published pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m7-debug) were read back from the public links, and their hashes match. Every number in this section comes from the PC and the simulator. The report from the Thor is [at its end](#thor-verification-14).

**Graphics** has three new rows, **Soft shadows**, **Rim light** and **Sun shadows**, see [the method](MILESTONE-7.md#light). These tests are new:

| Test | What it checks | Result |
| --- | --- | --- |
| `tools/light/test_light.py <serial>` | Without a game: how depth becomes distance, which way is up, where the sun stands while the camera turns, what throws a shadow, closed rooms, and two cameras by turns. 160 random scenes are compared with rays that the test follows by itself | 24679 of 24679 |
| `tools/light/picture_test.py <serial>` | The picture on the display with five own scenes: where it gets darker or brighter, what must not change, skies and horizons, a closed room, a wide picture, 3D on both screens, an HD pack, the menu, a restart and the software renderer | 103 of 103 |
| `tools/check_shaders.py` | Every shader that is new or changed, for OpenGL ES 3.1 and 3.2 | 52 of 52 |

### Do the tests notice a fault?

Copies of the code got one fault each, and the native test had to notice it: 166 of 166. A run with the address checker of the compiler found no fault in the use of memory.

### If the graphics chip refuses a shader

The simulator cannot tell whether the chip of the Thor takes every new shader. So the app keeps the reason if one is refused, and the game goes on without that part. A test build broke the shaders of the light, of the sun and of sharper textures on purpose, one after the other. The game went on each time, the other parts still worked, and **System → Last problem** had the message of the driver.

### The owner's games

Both ran in the simulator from the owner's own copies with all three kinds of light on Strong. The pictures of 12 saved places were compared by eye. In 45 places the test counted how much of the picture lies in the shadow of the sun, and 19 recorded walks and turns show how steady the sun stands. No run crashed.

| What was wrong | Where | Now |
| --- | --- | --- |
| The sun turned with the player | Outdoors in Animal Crossing, where the world rolls below the player like a log | It moves by 0.05° per picture at most |
| Bright lines on floors that end in the dark | Houses and the museum in Animal Crossing | Gone, the rim light follows the color of the surface |
| A whole picture in the shadow | A sky in a film of Phantom Hourglass | No sun shadows there |
| Shadows and rims on a painted sky | Prism Road | Gone, light ends earlier on what stands upright |
| A bright line where water meets the horizon | Prism Isle | Gone |
| Dark inside, because the walls have two sides | Prism Gallery | The sun shines through walls that keep nearly all of it out |
| Fine stripes on surfaces nearly in line with the sun | Trees in Prism Isle | Gone, a shadow is compared with the slope of the surface |

The lower four came from the own scenes. In both games, 3 to 51 percent of the picture lies in the shadow of the sun, except for that one sky.

### Speed

Measured at 4× resolution, two runs each. All of them had 60 pictures a second.

| Processor time per second | Prism Studio | Phantom Hourglass, village | Animal Crossing, in front of the house |
| --- | --- | --- | --- |
| Everything off | 0.44 and 0.47 s | 0.73 and 0.75 s | 0.64 and 0.65 s |
| Soft shadows, Strong | 0.47 and 0.50 s | 0.78 and 0.79 s | 0.66 and 0.73 s |
| Rim light, Strong | 0.49 and 0.52 s | 0.73 and 0.76 s | 0.63 and 0.70 s |
| Sun shadows, Strong | 0.52 and 0.61 s | 0.83 and 0.86 s | 0.73 and 0.77 s |
| All three | 0.50 and 0.52 s | 0.86 and 0.89 s | 0.76 and 0.79 s |
| All three and Sharp textures | 0.51 and 0.64 s | 0.91 and 0.94 s | 0.78 and 0.83 s |

The app itself needs 0.1 to 0.4 ms per picture to find the ground and the sun and to collect what throws a shadow. The rest is what OpenGL of the simulator needs to draw it. **The graphics chip of the PC draws the pictures here, so none of this predicts the Thor.**

One thing showed up beside this. The native code of every build so far is compiled without optimization, as Android's tools do it for debug builds. A test build with it needed 24 to 38 percent less processor time in the same three places. It is not part of this build, because it changes the whole emulator and needs tests of its own.

### Everything that worked before

- The app builds for arm64-v8a, armeabi-v7a and x86_64 from 76d7065b. APK SHA-256 `292b41a55f0cc951c01f87597c0142778063c00e268fe92fc0965e8ece82c2b7`, same signer and same permissions as the release before it. Every test in this list and the two tests of the light ran with this code, and those that need the app ran on exactly this file. The owner's games and the speed were tried with builds of the same day shortly before it.
- All 80 JVM tests and all 21 instrumentation tests passed.
- Sharper textures: 2649 of 2649 checks of `tools/textures/test_textures.py` and 41 of 41 of `tools/textures/scene_test.py`.
- Every older check passed with the light and the textures off: 137 of `tools/menu/one_panel_test.py`, 19 of `tools/widescreen/scene_test.py`, 55 of `tools/menu/menu_test.py`, 94 of `tools/menu/library_test.py` and 140 of `tools/states/resume_test.py`, the last ones with the saves in the app's own folder and next to the games.
- 15 views of the test scenes were compared with update 2 of Milestone 6, part 4, pixel by pixel, once with one panel and once with two. 14 are identical each time, and the last one, the panel test, only differs in its white dot, which always moves. One view with two panels had to be taken again, because the simulator had not shown the second panel of the older build yet. Then it was identical in three of three tries.

### Not tested

- Measured speed, heat and battery on the Thor. The owner's report below has no numbers.
- Other commercial games than these two. A game with a night or a sun of its own can look wrong with sun shadows.
- Input latency.

### Thor verification

**All six checks passed.** The owner installed the published build on their Thor and wrote on 2026-12-29: "They all passed". They supplied no measurements, and they did not say which games and which 3D resolution they used. The app reports a refused shader as **Last problem**, so check 6 also says that the graphics chip of the Thor took them all. This was the list for all four parts together, and the release notes have it with the same numbers:

1. Open **L3 → Graphics** in a game and try **Textures** with Smooth and Sharp. Then try **Soft shadows**, **Rim light** and **Sun shadows**, one after the other. Does every change show at once?
2. Set Textures to Sharp and the other three to Strong, and play for ten minutes with your usual 3D resolution. Is it as smooth as before? **System → Speed display** shows the speed in a corner, and 60 is full speed. If it is slower, which of the four makes the difference, and does a lower 3D resolution help?
3. Walk around and turn the camera with Sun shadows. Do the shadows stay on the ground, or do they jump, flicker or show stripes?
4. Look for faults: missing parts of figures, thin lines, black areas, shadows over menus or texts. Please note the game and the place. A photo helps.
5. Set Textures to Original and switch the other three off. Does the game look the same as before?
6. Look at the end of **L3 → System**. Is there a new **Last problem** or **Last crash**? Then please send the text. If your graphics chip refuses a part of this, the reason is there.
6. Look at the end of **L3 → System**. Is there a new **Last problem** or **Last crash**? Then please send the text.

## Milestone 7, update 1 · a faster emulator

App code [17b1ae81](https://github.com/aquabender/dsEmuRemastered/commit/17b1ae81). It is [published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m7-update-1-debug). Both files were read back from the public links, and their hashes match. The first numbers in this section come from the PC and the simulator. After the release, the same code was [measured on the owner's Thor](#on-the-thor-in-the-test-app). [What it is about](MILESTONE-7.md#update-1--a-faster-emulator).

### Does the faster code still do the same?

| Test | What it checks | Result |
| --- | --- | --- |
| 15 views of the older scenes, once with one panel and once with two | Every pixel, against the released Milestone 7 | Identical, except for the dot in the panel test that always moves and the number of the speed display. With the software renderer and two panels, that number was 46 and 48 in the old build and 60 in this one |
| 19 views with sharper textures and all three kinds of light on | The same | Identical, all 19, with one of three runs of the released build. Two views of Prism Studio are not quite the same in every run of that build either: up to 332 of 1228800 pixels in the soft shadow on the wall differ from run to run, by one of the 64 color steps of the DS |
| The compiler's own analysis | 41 files of this project, with all warnings | No fault. Three places that it pointed at always have their value before it is used |
| A strict build | The app ends as soon as code of this project does something that the C++ language does not define: numbers that are too large, places outside of an array, shifts that are too wide. 2807 such traps are in it | It never ended, in 163 checks of pictures and in 4 places of the owner's games and of Prism Studio, also with fast forward |
| A second strict build | The same for numbers that are not aligned in memory | It ended in one function that turns a line of a 3D picture around, for games with 3D on both screens. That is the core's own code, and ARM64 allows it. In the copy of this project it is corrected, with the same result for 400000 random lines. After that the build never ended, in 113 checks of pictures and in two places of the owner's games |

The strict builds leave out the core. It is the unchanged melonDS core, and every finished app of melonDS is compiled in the way that this build now uses.

### Speed

Both builds ran by turns in the same places, two runs each, at 4× resolution where nothing else is said. "Everything on" means Sharp textures and all three kinds of light on Strong.

| Processor time per second at normal speed | Milestone 7 | This build |
| --- | --- | --- |
| Prism Studio | 0.43 and 0.47 s | 0.32 and 0.33 s |
| Phantom Hourglass, in the village | 0.69 and 0.71 s | 0.43 and 0.64 s |
| The same place at 1× | 0.67 and 0.73 s | 0.44 and 0.48 s |
| The same place with everything on | 0.82 and 0.89 s | 0.65 and 0.65 s |
| Animal Crossing, in front of the town hall | 0.62 and 0.63 s | 0.44 and 0.48 s |
| The same place with everything on | 0.83 and 0.86 s | 0.59 and 0.64 s |

That is 24 to 34 percent less. The game ran at 60 pictures a second in both builds.

| Pictures per second with fast forward on Max | Milestone 7 | This build |
| --- | --- | --- |
| Prism Studio | 216 and 200 | 397 and 455 |
| Phantom Hourglass, in the village | 107 and 109 | 189 and 187 |
| The same place at 1× | 101 and 102 | 201 and 224 |
| The same place with everything on | 82 and 86 | 140 and 130 |
| Animal Crossing, in front of the town hall | 116 and 118 | 235 and 233 |
| The same place with everything on | 93 and 103 | 152 and 136 |

That is 1.5 to 2.1 times as many. Each number is the middle one of nine that the speed display showed within seven seconds. It jumps a lot, because it only looks at the last 30 pictures.

Other programs were running on the PC in all runs but the first one of Milestone 7. The display of the simulator then left out some pictures of both builds. **The PC draws the pictures and runs the game here, so none of this predicts the Thor.**

### The numbers in the menu

`PlayCostTest` has 6 new JVM tests: the first seconds, pauses and fast forward, the last minute, a slow game, a device that reports nothing, and batteries with other units. The part `speed` of `tools/menu/menu_test.py` has 5 new checks. It gives the simulator a battery with 34 °C and 4 V and reads the row in a running game, right after the start, after some seconds of play, after a pause and with the charger.

### Everything that worked before

- The app builds for arm64-v8a, armeabi-v7a and x86_64 from 17b1ae81. APK SHA-256 `d6773d220e0aadd6717892c61002d63f174356cdc4f78b25bff2a27035a5a05d`, same signer and same permissions as the release before it. All tests in this list that need the app ran on exactly this file.
- All 86 JVM tests and all 21 instrumentation tests passed.
- Light: 24679 of 24679 checks of `tools/light/test_light.py` and 103 of 103 of `tools/light/picture_test.py`. Textures: 2649 of 2649 of `tools/textures/test_textures.py` and 41 of 41 of `tools/textures/scene_test.py`. All 52 variants of the shaders compile.
- Widescreen: 90895 of 90895 of `tools/widescreen/test_widescreen.py` and 19 of 19 of `tools/widescreen/scene_test.py`.
- 60 of 60 of `tools/menu/menu_test.py`, 94 of 94 of `tools/menu/library_test.py`, 86 of 86 of `tools/states/test_states.py`, and 140 of 140 of `tools/states/resume_test.py` with the saves in the app's own folder and next to the games.
- 136 of 137 of `tools/menu/one_panel_test.py`. The last one was a fault of the test. It looked for the mark of the finger where the small screen lies over the touch screen, and the scene has a white dot there that always moves. The finger had arrived in the right place. The test leaves out that area now, and this part passed four times in a row after that.
- No crash in the log of the simulator.

### On the processor of the Thor

The owner connected their Thor with USB debugging on 2026-12-29. Four test programs ran there, without the app and only from the folder for temporary files. They contain calculations of this project, compiled for its processor with optimization. Nothing was installed or changed.

| Test | Result |
| --- | --- |
| `tools/widescreen/test_widescreen.py` | 90895 of 90895 |
| `tools/states/test_states.py` | 86 of 86 |
| `tools/light/test_light.py` | 24679 of 24679 |
| `tools/textures/test_textures.py` | 2649 of 2649 |

In its first run, the texture test had 7 failures. It painted slanted borders with fractions, and up to 13 texels that lie exactly on the line got the other color on this processor. So it had another picture to work on. Now the test paints with whole numbers, and all 12 borders come out the same on the Thor and in the simulator, to two decimals. The app did not change for this.

### On the Thor, in the test app

The owner said on 2026-12-29 that their Thor was free for this. [Twinleaf Test](DEVICE-TESTS.md) is the same app beside their own one. It was built twice from the code of this update: once with the emulator compiled the old way, as in every build up to Milestone 7, and once the new way. `tools/device/speed_test.py` played six places with both, by turns and two times each, at 4× resolution where nothing else is said. Both displays were on, and the Thor was connected to the PC. "Everything on" means Sharp textures and all three kinds of light on Strong.

| At normal speed | Processor time per second, old way | New way | Power of the whole Thor, old way | New way |
| --- | --- | --- | --- | --- |
| Prism Studio | 0.86 and 0.86 s | 0.61 and 0.63 s | 2.5 and 2.9 W | 2.4 and 2.5 W |
| Phantom Hourglass, in the village | 1.01 and 1.02 s | 0.66 and 0.67 s | 3.9 and 4.3 W | 2.9 and 2.8 W |
| The same place at 1× | 1.02 and 1.02 s | 0.66 and 0.66 s | 3.5 and 4.0 W | 2.5 and 2.6 W |
| The same place with everything on | 1.02 and 1.00 s | 0.73 and 0.73 s | 4.8 and 5.0 W | 3.6 and 3.5 W |
| Animal Crossing, in front of a house | 0.97 and 0.96 s | 0.62 and 0.61 s | 3.4 and 3.7 W | 2.8 and 2.8 W |
| The same place with everything on | 0.98 and 0.97 s | 0.68 and 0.67 s | 4.4 and 4.5 W | 3.4 and 3.5 W |

- **The processor has 28 to 37 percent less to do, and the whole Thor uses 22 to 33 percent less power** in the two games. In Prism Studio, a small scene, it is 10 percent. The home screen alone takes 1.6 to 2 W.
- Every place ran at 59.6 or 59.7 pictures a second with both builds, and 95 percent of them came within 16.8 ms.
- With the old way, the four middle cores ran at 2200 to 2500 MHz on average in the games, and with the new one at about 1650 MHz.
- The graphics chip has the same work in both builds: 12 percent of its time in the village, and 40 percent with everything on.

| Pictures per second with fast forward on Max | Old way | New way |
| --- | --- | --- |
| Prism Studio | 205 and 202 | 713 and 689 |
| Phantom Hourglass, in the village | 92 and 91 | 316 and 311 |
| The same place at 1× | 92 and 92 | 328 and 323 |
| The same place with everything on | 87 and 84 | 243 and 238 |
| Animal Crossing, in front of a house | 106 and 105 | 385 and 378 |
| The same place with everything on | 104 and 99 | 277 and 277 |

That is 2.7 to 3.6 times as many, more than on the PC. A game needs 60, so Phantom Hourglass had little left before when everything was on, and now it has four times what it needs. Each number is the middle one of nine.

**Warmth.** Both builds then played one place for 8 minutes, the old way first. Before the second run, the script waited until the Thor was as cool as before the first one. The numbers at the end are from the last minute.

| Phantom Hourglass in the village, everything on, 8 minutes | Old way | New way |
| --- | --- | --- |
| Processor at the start and at the end | 41.3 and 63.5 °C | 41.4 and 50.3 °C |
| Graphics chip | 40.1 and 59.4 °C | 40.2 and 50.5 °C |
| Board | 40.0 and 53.2 °C | 39.9 and 46.5 °C |
| Battery | 28.0 and 29.0 °C | 28.0 and 28.2 °C |
| Power on average | 5.1 W | 3.4 W |

The power is what comes in through USB, without what goes into the battery. The Thor measures both itself. How exact it is, nobody has checked, but it is the same measurement for both builds. The test app was emptied after each run, so the copies of the games are gone from the Thor.

**The owner's report from normal play, 2026-12-29.** The second line of **Speed** in their own app says for the last 60 seconds: 11.6 ms processor time per picture, 2.5 W, battery 27 °C. They did not say which game it was. The app shows the power only without the charger, so this comes from the battery. In the test app, the same number was 10 to 12 ms with this build and 14 to 17 ms the old way, which is the processor time per second in the first table divided by 59.7 pictures.

### Not tested

- How long the battery lasts, and how warm the outside of the Thor feels.
- Other commercial games than Phantom Hourglass and Animal Crossing.

### Thor verification

The build was published on 2026-12-29, and the release notes have this list with the same numbers. The comparison in 1 to 3 was made in the test app instead, see [above](#on-the-thor-in-the-test-app). The published build was then installed in the owner's own app over the cable, as a normal update, and not started there. The owner answered 5 on the same day, see their report above. 4, 6 and 7 are open. The first two are for the installed Milestone 7, **before** the update:

1. In the build that you have now, open **L3 → Controls → Buttons**, then **Key mapping**. Choose **Fast Forward (Toggle)** and press a button that your game does not use, for example L2. In **L3 → System**, set **Fast forward** to **Max** and **Speed display** to a corner.
2. Go to a place in a game and save a state there. Press L2 and watch the number in the corner for ten seconds. It jumps, so note the usual one. Press L2 again to play on normally.

After the update:

3. Load the same state with the same settings and press L2. Is the number higher than before?
4. Play for ten minutes without the charger. Is everything as it was: picture, sound, controls and speed?
5. Then open **L3 → Graphics** and look at the end, at **Speed**. What does the second line say?
6. Look at the end of **L3 → System**. Is there a new **Last crash** or **Last problem**? Then please send the text.
7. After a few days: does the Thor stay cooler, or does the battery last longer?

## Milestone 8, part 1 · smooth letters

App code [004053c1](https://github.com/aquabender/dsEmuRemastered/commit/004053c1f4e17244c4e052b66a022ad248557b6b). It is [published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-1-debug). Both files were read back from the public links, and their hashes match. The numbers come from the PC and the simulator, except those [from the owner's Thor](#smooth-letters-on-the-thor). [What it is about](MILESTONE-8.md#smooth-letters).

The first build of this part (8c79fd19) drew every letter from its own pixels. The owner did not like many of these letters, looked at pictures of other ways to draw them, and chose the one that is in the app now. The first build was never published.

These tests are new:

| Test | What it checks | Result |
| --- | --- | --- |
| `tools/letters/test_letters.py <serial>` | The letters without a game. It reads made-up fonts from a made-up game file, with every way to pack them and to number their characters, from 6000 damaged ones, and from files that try to take up all the memory or time. It draws letters with a made-up typeface: they fill the place of the game's letter, their strokes are as thick, their ends are round, and close strokes stay apart. Letters with wrong numbers and signs that are pictures are refused. It also draws thin letters, soft ones and those with a shadow or a frame from their pixels. It looks for letters on light and dark paper, in noise and in 1500 random changes | All ten parts passed, also with `--checked`, where the program ends as soon as it does something that C++ does not define |
| `tools/letters/scene_test.py <serial>` | The picture on the display with [Prism Letters](../tools/panel-test/README.md#prism-letters). All 244 letters are drawn with the typeface of the device, and nothing else changes. Texts that are still being written, a running number, a darker picture, the menu, a restart, other resolutions, and an HD pack at the same time | 51 of 51 checks passed |
| `LetterOutlinesTest` on the device | The outlines that the app gets from Android: their size and lines, the four ways to number characters, and signs that are no characters | 4 tests passed |
| `tools/packs/test_glyphs.py <pack> <serial>` | The letters of an HD pack, which the same code finds now | All passed |

The shaders for the letters are the ones that HD packs already had. They compile for OpenGL ES 3.1 and 3.2.

### While it is off

With **Original**, the app does none of this work, and the picture is the one of the release before. Ten test scenes were compared on both screens, as pictures of the whole display with both builds: plain ones, wide 3D, smooth and sharp textures, shadows with rim light and sunlight, and an HD pack. All ten are the same in every pixel.

### Do the tests notice a fault?

Copies of the code got one fault each, and `test_letters.py` had to notice it. Of 108 such copies, the test notices 103. The other five give the same letters as the right code: three lack a check or a rule that has a second one behind it, and two only search more than they have to. The first runs noticed fewer, so the test got more to look at, for example files that try to fill the memory, letters made of known strokes, letters that stand alone, the brightness of a screen, strokes that are close beside each other, and a font whose punctuation is right while its letters are not. None of it showed a fault of the app.

The new tests also found two faults of this work before anybody saw them:

| What was wrong | Why | Now |
| --- | --- | --- |
| The app could have ended when a letter with very soft edges stood at the very top of a screen | The search looked at a line above the picture that was not there. In the published builds only an HD pack with an unusual shadow could have led to it | There is enough space all around the picture. A letter in every place is a part of the test |
| Letters of a game got the place of the letters of an HD pack | On plain paper, a letter and the same one with a shadow in the color of the paper look alike | A pack always comes first |

### The owner's games

Five games ran in the test app on the owner's Thor, with the owner's own copies: Phantom Hourglass (USA), Spirit Tracks (USA, Rev 1), Mario Kart DS (USA), Professor Layton and the Curious Village (USA, Australia), and Animal Crossing: Wild World (USA, Rev 1). No picture of them and no letter from them is in this repository.

- The app finds 856 letters in Phantom Hourglass, 777 in Spirit Tracks, 1409 in Mario Kart DS, 403 in Professor Layton and 460 in Animal Crossing. It draws nearly all of them with the typeface. Three fonts of Animal Crossing keep the shape of their pixels, because they are pictures such as a heart or the weekdays.
- **Would it take wrong letters?** With the letters of the typeface moved in the alphabet on purpose, the app refused every font of the five games. With the right ones it took every font that has the letters of the alphabet.
- Speech boxes, name tags, questions, the text of a puzzle, message boxes, a help text and the name of a player got smooth, in the same places and colors, also green words in a black text.
- Places without such a text showed no false letters: maps, rooms, houses, a race, a shop sign that is part of the 3D world.
- "Menu" in Phantom Hourglass, the buttons of a puzzle in Professor Layton and the titles in Mario Kart are pictures, so they keep their pixels. So does the white text of the story in Professor Layton, which belongs to its 3D picture.
- Mario Kart writes the name of a kart twice, the second time as a shadow. The letters are smooth there, and a thin dark line of old pixels stays below them.

### Speed

The numbers of `test_letters.py`:

| What | Simulator | The owner's Thor |
| --- | --- | --- |
| Search for letters on a new page of text with 231 letters | 1.8 ms | 1.5 ms |
| The same page after a small change | 0.2 ms | 0.2 ms |
| Search in a screen full of noise in 8 colors, which has no letter | 6.0 ms | 6.3 ms |
| The same after a small change | 0.5 ms | 0.5 ms |
| Sort out 7000 letters after the start of a game | 11 ms | 9 ms |
| Draw one thin letter at 4× | 0.04 ms | 0.02 ms |

So a text that comes letter by letter costs little, and only a whole new screen costs a millisecond or two once. Finding out how to draw a letter takes longer, 1 to 2 ms each, so another thread does that beside the game.

### Smooth letters on the Thor

The owner allows the tests to use their Thor whenever it is plugged in. On 2026-12-30, [Twinleaf Test](DEVICE-TESTS.md) ran there, built from the same code, with copies of the five games. The copies were deleted afterwards.

- **The look:** Speech boxes, questions, messages, the values of a kart, the text of a puzzle and a story, as pictures of both panels. Every text of the kinds above was smooth and in its place. Where there was none, no false letters appeared.
- **The code:** all parts of `test_letters.py` passed on its processor too, also with `--checked`. Eight checks came into it afterwards, and those only ran in the simulator.
- **The speed:** the means of two measurements for each number, by turns with Original and Smooth, at 4× resolution:

| Place | Processor time per picture, Original | Smooth | Power of the whole Thor, Original | Smooth |
| --- | --- | --- | --- | --- |
| Spirit Tracks, a question with two answers | 9.5 ms | 9.8 ms | 2.5 W | 2.6 W |
| Professor Layton, the text of a puzzle | 8.8 ms | 9.1 ms | 2.6 W | 2.5 W |
| Phantom Hourglass, a speech box | 10.4 ms | 10.8 ms | 2.7 W | 2.8 W |
| Animal Crossing, a speech box | 10.7 ms | 11.0 ms | 2.6 W | 2.6 W |
| Mario Kart DS, a race | 11.4 ms | 12.3 ms | 2.7 W | 2.8 W |

Every place ran at 59.7 pictures a second, and 95 percent of them came within 16.7 ms. The race costs the most, because everything moves there and the app looks for letters in the whole picture. Smooth changes the power by 0.1 W at most, and two measurements of the same thing differ by up to 0.16 W.


### Everything that worked before

All of it ran on the final file, which has the libraries for all processor types (SHA-256 `c7054fbaa9cea422…`).

| Test | Result |
| --- | --- |
| Unit tests | 86 passed |
| `tools/check_shaders.py` | 52 of 52 programs compile |
| `tools/widescreen/test_widescreen.py` | 145 of 145 and 90750 of 90750 checks passed |
| `tools/states/test_states.py` | 86 of 86 |
| `tools/light/test_light.py` | 24679 of 24679 |
| `tools/textures/test_textures.py` | 2649 of 2649 |
| `tools/light/picture_test.py` | 103 of 103 |
| `tools/textures/scene_test.py` | 41 of 41 |
| `tools/widescreen/scene_test.py` | 19 of 19 |
| `tools/menu/menu_test.py` | 60 of 60 |
| `tools/menu/one_panel_test.py` | 137 of 137 |
| `tools/menu/library_test.py` | 94 of 94 |
| `tools/states/resume_test.py`, two times | 70 of 70 each time |
| Instrumentation tests | 25 passed |

`library_test.py` needed a correction. The ninth scene makes the second row of cards longer, and from its end the test did not find the way to a card in the first row. The app did not change for it.

### Not tested

- Normal play on the Thor. The checks there took some minutes, in the test app and with its own settings.
- Other commercial games than these five. Fonts with thousands of signs, as in Japanese games, only with made-up letters. Other devices, whose typeface can be another one.

### Thor verification

The owner has not tried it yet. This list goes into the release notes:

1. Talk to somebody in one of your five games. While the text is there, open **L3 → Graphics** and set **Letters** to **Smooth**. Do you like the letters? Are they in the same place, size and color? Is it as before when you set it back to **Original**?
2. Go back to the game with **Smooth** and read on. Do the letters come one by one as before? Does anything flicker, or is a letter missing, doubled or wrong?
3. Look at other texts: the title menu, items, numbers, signs. Titles and buttons that are pictures keep their pixels. Is there a text that looks worse than before?
4. If you have more games on your device: does the row offer **Smooth** there, or does it say that the letters stay as they are? Which games are these?
5. Play for ten minutes without the charger with **Smooth**. Is it as fluent as before? What does the second line of **Speed** say? The last time it was 11.6 ms, 2.5 W and 27 °C. And is there a new **Last crash** or **Last problem** at the end of **L3 → System**? Then please send the text.

## Milestone 8, part 1, update 1 · thinner letters

App code [e86ddd37](https://github.com/aquabender/dsEmuRemastered/commit/e86ddd37a57eb854b4cf6618615ea83ee68f8326). It is [published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-1-update-1-debug). Both files were read back from the public links, and their hashes match. In the simulator, the file from there was installed over the release before it, and the settings stayed. The numbers come from the PC and the simulator. The owner's Thor was not connected. [What it is about](MILESTONE-8.md#update-1--thinner-letters).

Only the pen that draws the letters changed. In the finished APK, everything except the library of the emulator is the same as in the build before, byte by byte.

### How bold the letters are

The ink of all letters and digits of a font, compared with the pixels of the game. 1.00 means as much ink as in the game. The three fonts with soft edges, two in Phantom Hourglass and one in Spirit Tracks, have two lighter shades. Their strength was read from a picture of Phantom Hourglass.

| Font | Build before | Now |
| --- | --- | --- |
| Phantom Hourglass, talk and menus | 1.19 | 1.01 |
| Phantom Hourglass, thin letters | 1.18 | 0.99 |
| Phantom Hourglass, small bold letters | 1.08 | 0.94 |
| Spirit Tracks, talk and menus | 1.16 | 0.99 |
| Spirit Tracks, small letters | 1.14 | 0.96 |
| Animal Crossing, talk and menus | 1.13 | 0.96 |
| Animal Crossing, small letters | 1.16 | 0.99 |
| Professor Layton, talk | 1.14 | 0.96 |
| Professor Layton, puzzles | 1.13 | 0.96 |
| Professor Layton, the name you enter | 0.90 | 0.77 |
| Mario Kart DS, menus and messages | 1.18 | 0.99 |
| Mario Kart DS, small letters | 1.14 | 0.96 |
| Mario Kart DS, letters with a frame | 1.00 | 0.86 |

The app takes the typeface for the same fonts as before, and for one sign more in Professor Layton. The same places in Phantom Hourglass, Animal Crossing and Spirit Tracks were looked at with the old letters, the build before and this one.

### What the tests check now

`scene_test.py` told letters of the typeface from letters drawn from their pixels by the amount of ink. With the thinner pen both have about the same. So it measures now how far the ink has moved, and it checks the thickness by itself. This was tried with three builds:

| Build | As bold as in the game | Come from the typeface |
| --- | --- | --- |
| Letters drawn from their pixels, never published | 4 of 4 | 0 of 4 |
| The build before | 0 of 4 | 4 of 4 |
| This build | 4 of 4 | 4 of 4 |

Copies of the code got one fault each once more, now 109 of them. At first `test_letters.py` missed three that it had noticed before: with the thinner pen, no letter in it was dense enough for the rule that keeps close strokes apart. Its letters are denser now, and it notices 104 copies. The other five are the ones that [give the same letters as the right code](#do-the-tests-notice-a-fault-2). The app did not change for it.

### Everything on the final file

SHA-256 `d53c25d804aedfac…`, with the libraries for all processor types. The tests ran on two simulators side by side.

| Test | Result |
| --- | --- |
| Unit tests | 86 passed |
| `tools/check_shaders.py` | 52 of 52 programs compile |
| `tools/letters/test_letters.py`, also with `--checked` | All ten parts passed |
| `tools/letters/scene_test.py` | 55 of 55 |
| Letters on Original, ten scenes | The same picture as before Milestone 8, pixel by pixel. In one of them a small square moves all the time, so it was left out |
| `tools/packs/test_glyphs.py` | All passed |
| `tools/widescreen/test_widescreen.py` | 145 of 145 and 90750 of 90750 |
| `tools/states/test_states.py` | 86 of 86 |
| `tools/light/test_light.py` | 24679 of 24679 |
| `tools/textures/test_textures.py` | 2649 of 2649 |
| `tools/light/picture_test.py` | 103 of 103 |
| `tools/textures/scene_test.py` | 41 of 41 |
| `tools/widescreen/scene_test.py` | 19 of 19 |
| `tools/menu/menu_test.py` | 60 of 60 |
| `tools/menu/one_panel_test.py` | 137 of 137 |
| `tools/menu/library_test.py` | 94 of 94 |
| `tools/states/resume_test.py`, two times | 70 of 70 each time |
| Instrumentation tests | 25 passed |

### Not tested

- This build on the Thor. The speed was not measured again, because the work for a letter is the same.
- Normal play, and other games than these five.

### Thor verification

The owner has not tried it yet. This list goes into the release notes:

1. Talk to somebody in one of your five games. While the text is there, open **L3 → Graphics** and set **Letters** to **Smooth**. How bold are the letters now: right, still too bold, or too thin?
2. Look at small texts too: menus, items, numbers. Are they easy to read?
3. Read on with **Smooth**. Do the letters come one by one as before? Does anything flicker, or is a letter missing, doubled or wrong?
4. If you have more games on your device: does the row offer **Smooth** there, or does it say that the letters stay as they are? Which games are these?
5. Play for ten minutes without the charger with **Smooth**. Is it as fluent as before? What does the second line of **Speed** say? And is there a new **Last crash** or **Last problem** at the end of **L3 → System**? Then please send the text.

## Milestone 8, part 2 · Textures tab

App code [73a38050](https://github.com/aquabender/dsEmuRemastered/commit/73a380500d80a47e1f1b73b8e433908dc64a8462). It is [published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-2-debug). Both files were read back from the public links, and their hashes match. The numbers come from the PC and the simulator. The owner's Thor was not connected. [What it is about](MILESTONE-8.md#textures-tab).

### The list

`tools/textures/texture_test.cpp` has 4728 checks now, 2079 more than before. The new ones fill the list with textures of all seven formats and compare each one with the picture that the scene shows. They also check the names, the order, both limits, and that nothing of the game before stays behind.

`tools/textures/list_test.py` is new. It opens the tab in the running app and looks at the scenes of this project:

| Part | Checks | What it checks |
| --- | --- | --- |
| list | 10 | The list has what the scene shows, with names that fit into a pack. Other colors make another texture, and another place in memory does not. On **Original**, the tab says why nothing new comes in, and keeps the list. Another game starts with an empty one |
| save | 70 | The saved file, see below |
| film | 2 | Eight seconds of a film add a few pictures. An eye that blinks adds all of its pictures |

The tab was looked at on panels that are 590, 538 and 400 dp wide, and in the light and the dark look. The lower panel of the Thor is 538 dp wide. The pad alone reaches everything.

### The saved file

The scene [Prism Gallery](../tools/panel-test/README.md#prism-gallery) has textures of all seven formats. The test saves them in the app and opens the zip by itself:

- Every file in it is complete, and `pack.json` names all images.
- The originals look like the art that went into the scene. The test has its own decoder for that, and no color is off by more than 1 of 255.
- The app imports its own file, and the picture is then like that with **Textures → Sharp**.

Ten more tests cover what is hard to reach by hand: Cancel, a file that would get too large, a place that cannot be written to, and a game that ends while the app is writing.

### Five commercial games

These are the owner's own copies, in the simulator. The app saved the textures of each game, which took about three seconds, and imported the file again. Every file was complete and accepted. Then the same places were compared with the pack, with **Textures → Sharp** and with **Original**:

| Game | Textures in the list | On the screens | Pixels that differ, pack and Sharp | Pixels that differ, Original and Sharp |
| --- | --- | --- | --- | --- |
| Phantom Hourglass, two places | 33 | 23 | 3.5 and 1.1 % | 22.7 and 31.0 % |
| Animal Crossing: Wild World, two places | 42 | 28 | 0.1 and 0.4 % | 15.1 and 17.7 % |
| Spirit Tracks | 14 | 13 | 0.8 % | 7.0 % |
| Mario Kart DS, a race | 15 | 15 | 1.6 % | 20.7 % |
| Professor Layton and the Curious Village, two places | 120 | 15 | 4.0 and 1.1 % | 0 % |

So the pack looks like the filter. The rest has two reasons: things move between two pictures, and a pack also replaces flat pictures that the filter leaves alone. Professor Layton draws its figures that way. The filter changes nothing there, and with the pack the figures get smooth.

### What it costs

Processor time of the app for one second of a game in the simulator, two rounds by turns, with no pack and no filter:

| Game | Published build | This build |
| --- | --- | --- |
| Phantom Hourglass | 574 and 577 ms | 571 and 549 ms |
| Mario Kart DS | 550 and 552 ms | 545 and 560 ms |

The two rounds of the same build differ as much as the builds do. The first version of the list cost about two percent. It read the texture memory in every picture, and this one only does so for every third one or when a bank of the memory moves.

### Faults that the tests found

- The end of the zip was damaged, because Android cannot change the compression in the middle of a file. The app's own import refused it. The images are packed already, so nothing is compressed a second time now.
- For four formats, a setting that has no effect there got into the name of the texture, and no pack could match it.
- After **Cancel**, the tab stayed at "Writing".
- A file could get larger than the app can import.
- When the home screen started another game while the menu was open, the menu of the game before stayed open. This is older than the tab. `tools/menu/menu_test.py` has a new part for it.

### Do the tests notice a fault?

Copies of the code of the list got one fault each, 16 in all, for example a missing limit, another order, or the colors of the wrong place. The native tests notice 15 of them, one only since a check was added for it. The other one gives the same list as the right code.

### Everything on the final file

SHA-256 `8e996340b29b9fd4…`, with the libraries for all processor types. The tests ran on two simulators side by side.

| Test | Result |
| --- | --- |
| Unit tests | 92 passed |
| Tests in the app | 29 passed |
| `tools/check_shaders.py` | 52 of 52 programs compile |
| `tools/textures/test_textures.py` | 4728 of 4728 |
| `tools/textures/list_test.py` | 82 of 82 |
| `tools/textures/scene_test.py` | 41 of 41 |
| `tools/letters/test_letters.py`, also with `--checked` | All ten parts passed |
| `tools/letters/scene_test.py` | 55 of 55 |
| `tools/packs/test_glyphs.py` | All passed |
| `tools/widescreen/test_widescreen.py` | 145 of 145 and 90750 of 90750 |
| `tools/widescreen/scene_test.py` | 19 of 19 |
| `tools/states/test_states.py` | 86 of 86 |
| `tools/states/resume_test.py`, two times | 70 of 70 each time |
| `tools/light/test_light.py` | 24679 of 24679 |
| `tools/light/picture_test.py` | 103 of 103 |
| `tools/menu/menu_test.py` | 66 of 66 |
| `tools/menu/one_panel_test.py` | 137 of 137 |
| `tools/menu/library_test.py` | 94 of 94 |
| Original, ten scenes | The same picture as in the published build, pixel by pixel. In one of them a small square moves all the time, so it was left out |
| Installed over the published build | All 30 files with settings, profiles and saves stay as they were |

### Not tested

- This build on the Thor: how it looks there, and what the list costs.
- Other games than these five, and long sessions. The limits of the list and of the file were tested with small numbers.
- Painting over the images in a real program. The test only changes them by itself.

### Thor verification

The owner has not tried it yet. This list goes into the release notes:

1. Start one of your 3D games with **Enhanced** and walk around for a moment. Press **L3** and go to **Textures**. Are the textures of this place there? Move through them with the pad and with a finger, and choose some. Do both large pictures look right?
2. Press **Save file** and choose a place. Close the menu while it is still writing. Does the game go on, and does a message tell you when the file is there?
3. Go to **Packs** and import this file. Every texture in the game should be sharper now. Is one missing, or does one look wrong?
4. If you like, open the zip on a PC, paint something big over one image in the folder **textures**, zip everything again and import it. Do you see it in the game?
5. Play for ten minutes without the charger. Is it as fluent as before? What does the second line of **Speed** say? And is there a new **Last crash** or **Last problem** at the end of **L3 → System**? Then please send the text.

## Milestone 12, part 1 · A new look, and the library like a 3DS

App code [15044b89](https://github.com/aquabender/dsEmuRemastered/commit/15044b899929d34ca8f84b46b182a8122340ed37). It is [published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-1-debug). Both files were read back from the public links, and their hashes match. The owner has not tried it yet. The numbers come from the PC and the simulator.

### The two looks

`LookTest.kt` has five tests that run on the PC:

- Every text has enough contrast in both looks, for 125 colors of a game. That is 4.5 to 1 for normal text and 3 to 1 for the thick line around what is chosen.
- The color of a game comes from the strongest color of its icon. A gray, black or white icon gives none.
- The blurred picture behind the dark look gets dark enough for white text, also when the game shows pure white.
- The blur keeps an even area as it is and spreads a single point evenly.
- Of two screens, the one with more in it is chosen for the last scene.

All ten tabs of a running game were looked at in both looks, on panels that are 538 and 400 dp wide. The lower panel of the Thor is 538 dp wide.

### The library

`tools/menu/library_test.py` was rewritten for the new library:

| Part | Checks | What it checks |
| --- | --- | --- |
| tiles | 11 | What a tile and the upper picture show: names, icons, the last scene, and what is marked |
| pad | 8 | The pad goes through tiles and buttons, and every key does what the line at the bottom says. **X** asks first |
| sorting | 3 | The four orders, also after a restart |
| many | 4 | 69 games: a held cross goes to the last row and back, and a new order begins at its first game |
| names | 13 | Rename, and the search with its question for a name |
| every | 6 | The page for all games: settings, order, look, a search for new games, and the menu of the console |
| tabs | 18 | The tabs of a game that is not running |
| places | 8 | Continue, and what is asked when a place is damaged or from another version |
| scenes | 4 | Which picture a tile shows: the last scene, the one of the newest state, or the icon |
| once | 2 | Starting over counts for one start only |
| states | 8 | States from the library: start from one, play from there, delete |
| packs | 4 | Import and remove a pack there |
| profiles | 3 | Export and import of a profile |
| panels | 12 | Both panels: what each one shows, also after sleep, after a game, and when the lower one goes away and comes back |
| touch | 10 | The same with a finger |

`tools/menu/one_panel_test.py` and `tools/menu/menu_test.py` go through the new menus too. Only the places that a finger has to hit changed in them.

### On a second screen like the one of a Thor

The simulator can have a real second screen with 1240x1080 pixels at 369 dpi, like the lower panel of the Thor. The library, its tabs and a running game were looked at on both screens in their full size, in both looks. Five commercial games of the owner were in the library for that. Each one shows its last scene, its own color and its name, and nothing is cut off. The copies are gone from the simulator.

### What it costs

The drawing of a running game did not change. Processor time of the app for one second of a scene in the simulator, as the median of four rounds in a mixed order:

| Scene | Published build | This build |
| --- | --- | --- |
| Prism Studio | 529 ms | 536 ms |
| Prism Isle | 541 ms | 510 ms |

The rounds of the same build differ by up to 81 ms.

### Faults that the tests found

- After a start with an empty library, the pad was on a button and not on the first game.
- The buttons above the games never showed their names.
- The library came back scrolled to another place.
- After a new order, a long library could stay at its end while its first game was chosen.
- A tap on a game while the search was open left the question on the upper panel.
- On a panel as wide as the lower one of the Thor, the line with the facts of a game was cut off.

One more fault is older than this build:

- With the menu open, the picture behind it could keep its coarse textures until the game went on, for example after **Original** and back. Better textures are made beside the game, and a game that stands still only draws a few frames. The DS shows a 3D picture one frame after it was drawn, so nobody saw the first complete picture when it was also the last one. This was so since Milestone 7. In the simulator it happened in 9 of 30 changes, with the published build in 2 of 10. With the fix, all 21 were right, and `tools/textures/scene_test.py` now does it nine times.
- Smooth letters had the same gap when the app was not ready with a letter in time. A private build that gets ready half a second late never showed them behind the menu. With the fix, they all come.

### Two checks that were too strict

- A line that a finger draws out of the small touch screen had to begin left of its middle. The scene looks at the pen once per frame, and a finger that already moves in that frame is 1 to 3 pixels further. That happened in 9 of 184 lines with this build and in 6 of 184 with the published one, so the check now allows the way of one frame.
- The texture list had to have exactly 12 textures after the scene had moved them. While it moves them, some are black for one frame, and the list looks at every third frame. The test now tries again when it has hit that one.

### Everything on the final file

SHA-256 `42953a663de5b2c6…`, with the libraries for all processor types. The tests ran on two simulators side by side.

| Test | Result |
| --- | --- |
| Unit tests | 97 passed, 5 of them new |
| Tests in the app | 29 passed |
| `tools/check_shaders.py` | 52 of 52 programs compile |
| `tools/textures/test_textures.py` | 4728 of 4728 |
| `tools/textures/list_test.py` | 82 of 82 |
| `tools/textures/scene_test.py` | 42 of 42 |
| `tools/letters/test_letters.py`, also with `--checked` | All ten parts passed |
| `tools/letters/scene_test.py` | 55 of 55 |
| `tools/packs/test_glyphs.py` | All passed |
| `tools/widescreen/test_widescreen.py` | 145 of 145 and 90750 of 90750 |
| `tools/widescreen/scene_test.py` | 19 of 19 |
| `tools/states/test_states.py` | 86 of 86 |
| `tools/states/resume_test.py`, two times | 70 of 70 each time |
| `tools/light/test_light.py` | 24679 of 24679 |
| `tools/light/picture_test.py` | 103 of 103 |
| `tools/menu/menu_test.py` | 66 of 66 |
| `tools/menu/one_panel_test.py` | 137 of 137 |
| `tools/menu/library_test.py` | 114 of 114 |
| Original, ten scenes | The same picture as in the published build, pixel by pixel. In one of them a small square moves all the time, so it was left out |
| Installed over the published build | All 38 files with settings, profiles and saves stay as they were |

### Not tested

- This build on the Thor, because it was not connected: how the new look and the library feel there, and whether a last scene looks right with its graphics chip.
- A library with more than 69 games.
- Android 7. The letters stay those of the device there.

### Thor verification

The owner has not tried it yet. This list goes into the release notes:

1. Open the app. Your games should be on the lower screen and the chosen one big on the upper one. Move with the cross and with a finger. Is it fluent?
2. Start a game, walk somewhere and leave it with **L3 → Stop**. Does its tile show that place? Is the picture on the upper screen sharp? Then press the button for **Continue**: does it go on there?
3. Press **L1** or **R1** on a game. Do its tabs open on the lower screen? Look through them, also in a running game with **L3**. Is anything hard to read or cut off?
4. Switch on **Dark look** in **System**, in a game and in the library. Do you like it with your games? Is every text easy to read?
5. Try the three buttons above the games: search for a part of a name, change the order, and look at the page behind **Settings**. Is something missing that you have used before?

## Milestone 12, part 2 · The quick page, and states with pictures and names

App code [5b4292d5](https://github.com/aquabender/dsEmuRemastered/commit/5b4292d50110028264dc46279f60c08c3227b5c1), published as [twinleaf-m12-part-2-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-2-debug). The owner has not tried it yet. The numbers come from the PC and the simulator.

### The quick page

The parts `games` and `pins` of `tools/menu/menu_test.py`:

- **Quick save** keeps the place and the menu stays open. **Quick load** brings that moment back. Without a quick state it says so and does nothing.
- Somebody who opens the menu and presses right, right and **A** at once does not save by mistake.
- The menu can close right after **Quick save**. The state still gets its own two pictures.
- **Picture** and **Volume** are pinned at first. **X** takes one away and brings another one, and so does a finger that stays on a setting.
- A pinned setting does on the first page what it does in its own tab.

`AgeTest.kt` has three tests that run on the PC, for how the page says how old the quick state is. The clock of the device may have been wrong.

### States

The part `games` of `tools/menu/menu_test.py`, and the new part `named` of `tools/menu/library_test.py`:

- A new state takes the first free place.
- A name stays when another state is saved in its place, and after a restart of the app. It goes with the state.
- The library can give a name and take it away.
- The card of a state has its sharp picture. One that is older than its state does not count, because an older build can have saved another state there since. Then, and for a state of an older build, the small picture is there.
- Both pictures go with the state.

### How it looks

The simulator had a second screen like the lower one of a Thor, with 1240x1080 pixels at 369 dpi. Both pages were looked at there in Animal Crossing, with named states from four places, in the light and in the dark look. They were also looked at beside the game on one panel, and the states in the library. Nothing is cut off. The copies of the owner's games are gone from the simulator.

### Faults that were found on the way

- Right after the menu had opened, the app did not know yet whether there is a quick state, and the pad could not go to **Quick load**. Somebody quick would have saved over the state that they wanted to load. All three buttons have their places from the first moment on now.
- When the menu closed before a state was saved completely, the state kept the pictures of the one before it. That could happen in the older builds too. A state is now finished without the menu.
- The library takes the touch screen for the circle of the stylus from the newest state. With the new pictures it would have got the wrong screen, so it reads the small picture of both screens for that.
- A quick save that fails only said so for two seconds on the upper panel. Now its button says **Not saved** too.
- The bin of an HD pack had lost its name for screen readers, because a button with only an icon names itself now. The first complete run found it, as the test looks for the bin by that name. Everything was built and tested again after that.
- Three more checks failed in the complete runs, and there the tests were wrong. One looked for a picture while the old one was gone and the new one was not there yet. One tapped where **Play** used to be. One expected a setting that an earlier part had changed. They are repaired, and they passed on the final file.

### Everything on the final file

SHA-256 `896689c904f43308…`, with the libraries for all processor types. The tests ran on two simulators side by side.

| Test | Result |
| --- | --- |
| Unit tests | 100 passed, 3 of them new |
| Tests in the app | 29 passed |
| `tools/check_shaders.py` | 52 of 52 programs compile |
| `tools/textures/test_textures.py` | 4728 of 4728 |
| `tools/textures/list_test.py` | 82 of 82 |
| `tools/textures/scene_test.py` | 42 of 42 |
| `tools/letters/test_letters.py`, also with `--checked` | All ten parts passed |
| `tools/letters/scene_test.py` | 55 of 55 |
| `tools/packs/test_glyphs.py` | All passed |
| `tools/widescreen/test_widescreen.py` | 145 of 145 and 90750 of 90750 |
| `tools/widescreen/scene_test.py` | 19 of 19 |
| `tools/states/test_states.py` | 86 of 86 |
| `tools/states/resume_test.py`, two times | 70 of 70 and 69 of 70, see below |
| `tools/light/test_light.py` | 24679 of 24679 |
| `tools/light/picture_test.py` | 103 of 103 |
| `tools/menu/menu_test.py` | 81 of 81 |
| `tools/menu/one_panel_test.py` | 137 of 137 |
| `tools/menu/library_test.py` | 122 of 122 |
| Original, ten scenes | The same picture as in the published build, pixel by pixel. In one of them a small square moves all the time, so it was left out |
| Installed over the published build | All 27 files with settings, profiles, saves, states and pictures stay as they were |

One check of `resume_test.py` failed in one of the two runs. That test ends the app at twelve moments after Home and looks which place is there then. No place was lost. At 0.3 seconds the new one was not complete yet. The other simulator was busy with the menu test then. This part was then repeated four times with this build and four times with the published one, in mixed order. It passed every time, and with both builds the new place was there after 0.14 to 0.18 seconds. So the load on the PC is the most likely reason.

### Not tested

- This build on the Thor, because it was not connected.
- The keyboard on the screen. The simulator has one of its own, so the question for a name was only seen without it.
- The quick page in hardcore mode, which needs an account at RetroAchievements. Quick load is off there, as loading a state always was.
- A states folder on a slow memory card.
- What the second picture costs when somebody saves with a button during the game. It is made once per save, in the thread that draws.
- The menu over the DS's own firmware menu. It has no states there, so Resume is the only large button.

### Thor verification

The owner has not tried it yet. This list is in the release notes:

1. Open the menu in a game with **L3**. Press **Quick save**, walk on, open the menu again and press **Quick load**. Are you back, and does the button show the right picture?
2. Make states at two or three places in the **States** tab. Are the pictures sharp, and is the newest state beside **New state**?
3. Give a state a name with the pencil. Does the keyboard open on the upper screen? Is the name also in the library, in the **States** tab of that game?
4. Hold a finger on the name of a setting that you use often. Is it on the first page then, and does it work there? Hold a finger on it there: is it gone again?
5. Look at both pages in the other look, with **System → Dark look**. Is everything easy to read?

## Milestone 12, part 2, update 1 · A clearer glass

App code [60da74a5](https://github.com/aquabender/dsEmuRemastered/commit/60da74a5209e7d90fd89320f879e100f68d0b8e8), built for all processor types, SHA-256 `d05b6d8265c4ccfc5f4f28500ae7f11e4f0426a97937cea67c6988e32a145ff9`, published as [twinleaf-m12-part-2-update-1-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-2-update-1-debug). The owner has not tried it yet. The numbers come from the PC and the simulator.

The owner asked why the dark look is not as see-through as the sketch that they had chosen. Its picture was blurred about five times as much. On the way, a fault of parts 1 and 2 was found and fixed: the library could freeze after sleep.

### Beside the sketch

The same scene of a game in the sketch and in both builds, on a panel like the lower one of the Thor. It was measured at the left and right edge of the page, where nothing lies over the picture. Light is the mean luminance from 0 to 1. Detail is how much the colors change from top to bottom, from 0 to 255. It is close to 0 where only clouds are left.

| Place | | Sketch | Part 2 | Now |
| --- | --- | --- | --- | --- |
| Top | Light | 0.065 | 0.034 | 0.052 |
| | Detail | 3.5 | 1.4 | 5.8 |
| Middle | Light | 0.045 | 0.041 | 0.047 |
| | Detail | 4.3 | 2.8 | 5.2 |
| Bottom | Light | 0.036 | 0.042 | 0.045 |
| | Detail | 3.4 | 0.6 | 1.8 |

I also looked at three more games, at the library and at one panel. Pictures from them are not in the repository, because they show commercial games.

### Text on it

`LookTest` makes glass of four difficult pictures, for example of a white one. On its brightest place, white text has a contrast of at least 6:1 and the small gray text of at least 4.5:1. On a card in front of it they have 5.5:1 and 4.5:1. Another test puts a figure on three grounds and makes sure that it still stands out and has not moved.

### Time

`GlassTest` in the simulator: 46 ms for a picture with 1280 x 960 pixels, 24 ms for 1280 x 720, and 13 ms for one in the library. That happens away from the main thread, so neither the game nor the menu waits for it.

### After sleep

The library on two panels: leave it, open it again, sleep, wake up, press a key.

| Build | Wake-ups | Without an answer to the key |
| --- | --- | --- |
| Milestone 8, part 2 | 13 | 0 |
| This update before the fix, with the same library as the published part 2 | 8 | 2 |
| This update | 24 | 0 |

The new part `waking` of `library_test.py` does this six times. On two simulators, the library froze at the second time before the fix.

### Everything on the final file

| Test | Result |
| --- | --- |
| Unit tests | 101 of 101 |
| Tests in the app on Android, with the new `GlassTest` | 30 of 30 |
| `tools/packs/test_glyphs.py` | All checks passed |
| `tools/textures/test_textures.py` | 4728 of 4728 |
| `tools/textures/list_test.py` | 82 of 82 |
| `tools/textures/scene_test.py` | 42 of 42 |
| `tools/letters/test_letters.py`, also with `--checked` | All ten parts passed |
| `tools/letters/scene_test.py` | 55 of 55 |
| `tools/widescreen/test_widescreen.py` | 145 of 145 and 90750 of 90750 |
| `tools/widescreen/scene_test.py` | 19 of 19 |
| `tools/states/test_states.py` | 86 of 86 |
| `tools/states/resume_test.py`, two times | 70 of 70 both times |
| `tools/light/test_light.py` | 24679 of 24679 |
| `tools/light/picture_test.py` | 103 of 103 |
| `tools/menu/menu_test.py` | 81 of 81 |
| `tools/menu/one_panel_test.py` | 136 of 137, see below |
| `tools/menu/library_test.py`, with the new part | 123 of 123 |
| Shaders, checked with glslc | 52 of 52 |
| Original, ten scenes | The same picture as in the published build, pixel by pixel. In one of them a small square moves all the time, so it was left out |
| Installed over the published build | All 30 files with settings, profiles, saves, states and pictures stay as they were |

In `one_panel_test.py`, the picture was not right once after a visit to the home screen with the menu open. That check then passed four times alone and three times in the same order as before with this file, and four times with the published one. Its cause is not known. The test prints what it sees if it happens again.

The first run of the day had many failures, and they were my own doing. A second screen from taking the pictures was still plugged into both simulators. The affected parts ran again without it. That repeated run is also where the fault after sleep came to light.

### Not tested

- Nothing of it has run on the Thor yet. Its panels may show dark colors in another way than a PC.
- How long the glass takes there.

### Thor verification

1. Open the menu in a game with **System → Dark look** on. Do you recognize the place behind the cards?
2. Is the small gray text easy to read, also over a bright scene such as snow or a white page?
3. Go through the library with the pad. Does the picture behind the games change smoothly?
4. Leave the app with Home, open it again, let the Thor sleep in the library for a few seconds and wake it up. Do both screens come back, and does the pad work? Do it three or four times.

## Milestone 8, part 3 · Remastered and Re-Game

App code [a09296ab](https://github.com/aquabender/dsEmuRemastered/commit/a09296ab). It is [published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-3-debug) since 2027-01-02. Both files were read back from the public links, and their hashes match. The file with all three processor types has the SHA-256 `bdbaba0e8f83af943a95fd7973d55779af69804d4df360f73d0901f256d2ee61`. The tests below ran with this file in the simulator.

![The same text with Original, Smooth, Remastered and Re-Game](avd/letter-looks.jpg)

### How bold the letters are

The ink of all letters of a font, compared with the pixels of the game. 1.00 means as much ink as in the game. The fonts are those of the owner's five games.

| Font | Smooth | Remastered | Re-Game |
| --- | --- | --- | --- |
| Phantom Hourglass, talk and menus | 0.97 | 1.01 | 1.00 |
| Phantom Hourglass, thin letters | 0.98 | 1.59 | 0.98 |
| Phantom Hourglass, small bold letters | 0.93 | 0.78 | 0.95 |
| Spirit Tracks, talk and menus | 0.96 | 1.00 | 0.98 |
| Spirit Tracks, small letters | 0.96 | 1.29 | 0.98 |
| Animal Crossing, talk and menus | 0.95 | 1.28 | 0.97 |
| Animal Crossing, small letters | 0.98 | 1.08 | 1.00 |
| Professor Layton, talk | 0.97 | 1.35 | 0.96 |
| Professor Layton, puzzles | 0.95 | 1.09 | 0.97 |
| Professor Layton, the name you enter | 0.78 | 0.89 | 0.77 |
| Mario Kart DS, menus and messages | 0.98 | 1.63 | 0.99 |
| Mario Kart DS, small letters | 0.96 | 1.31 | 0.99 |
| Mario Kart DS, letters with a frame | 0.87 | 0.77 | 0.88 |

**Remastered** has the same shape and thickness in every game, so it is bolder than the thin letters of most games. **Re-Game** follows each game. Two fonts are bold in the game, and their letters get thinner with **Smooth** and **Re-Game**: the name you enter in Professor Layton, and the letters with a frame in Mario Kart DS.

### What the tests check now

- `test_letters.py` has a new part. Every promised letter and sign has a drawing, in all four ways that games number their letters. In five kinds of fonts, each letter and digit starts and ends within 0.45 pixels of the DS above and below where the game's letter does, and within 0.9 at the sides. A sign that is a picture stays as it is. 400 fonts with random pictures in the place of letters do no harm.
- `scene_test.py` has a new part. With both looks, every letter on both screens is drawn again, only letters change, and their ink is within its limits. In the menu, each step to the right shows the next look at once, and the steps back show the same pictures as before.

### Results

| Test | Result |
| --- | --- |
| Unit tests | 101 passed |
| `tools/letters/test_letters.py`, also with `--checked` | All eleven parts passed |
| `tools/letters/scene_test.py` | 97 of 97 |
| `tools/menu/menu_test.py` | 81 of 81 |
| Installed over the published build | 0 of 17 files with settings, profiles, saves and states changed |
| The new letters in the libraries for all three processor types | 123 of 123 signs in each |
| The same talk in Spirit Tracks and Professor Layton, in all four looks | Looked at, every letter is right |
| All other tests of this project | Not run with this file. The owner wanted it published at once |

### Not tested

- Nothing of it has run on the Thor.
- The time that a letter takes there. On the PC, all letters of a font take 10 to 35 ms together in the finest size, spread over several pictures, and each one is drawn only once.
- Games in Japanese.

### Thor verification

This list goes into the release notes:

1. Talk to somebody in one of your games. While the text is there, open **L3 → Graphics** and go through the four choices of **Letters**. Do **Remastered** and **Re-Game** look like the pictures you liked?
2. Is **Remastered** easy to read in small texts too, such as menus, items and numbers?
3. Is **Re-Game** as thick as the letters of the game?
4. Read on for a while with each of them. Do the letters come one by one as before? Does anything flicker, or is a letter missing, doubled or wrong?
5. If you have a game with é, ü, ñ or ß: do these look right?
