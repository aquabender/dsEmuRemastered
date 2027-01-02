# Twinleaf DS · development log

Branch `thor-dual-screen`. Milestones 1 to 3 part 3 are confirmed on the Thor. Milestone 4 and [Milestone 5](MILESTONE-5.md) are published. The owner found wrong sides in Phantom Hourglass with Milestone 5. [Update 1](MILESTONE-5.md#update-1) fixes them. That and part 1 of [Milestone 6](MILESTONE-6.md), one menu with tabs, are published and confirmed on the Thor. Part 2, a game that goes on where it was left, and [update 2](MILESTONE-5.md#update-2) of Milestone 5, which fixes what showed up with Animal Crossing in the simulator, are published too. The owner confirmed both on 2026-12-27, except for two faults with Phantom Hourglass. [Update 3](MILESTONE-5.md#update-3) fixes these two and is published. The owner confirmed it on 2026-12-28. The patches of Milestone 4 have no report from the Thor yet. Part 3 of Milestone 6, the [library](MILESTONE-6.md#library) with cards and the same tabs for every game, is published too, and the owner confirmed it on 2026-12-28. Part 4, [one panel](MILESTONE-6.md#one-panel), is published too. On their Thor, the owner found a crash when they went from one panel back to both. A fix is published, and the owner confirmed on 2026-12-29 that the crash is gone. [Update 2](TESTS.md#milestone-6-part-4-update-2--the-wait-behind-the-crash) also ends the wait behind it and is published. The owner confirmed it the same day, so Milestone 6 is complete. [Milestone 7](MILESTONE-7.md), sharper textures and light, has its go-ahead since 2026-12-29. It is built, tested in the simulator and published, and the owner confirmed it on their Thor. Its [update 1](MILESTONE-7.md#update-1--a-faster-emulator), a faster emulator, is published too and measured on the Thor. Part 1 of [Milestone 8](MILESTONE-8.md), smooth letters, is published since 2026-12-30. It was tested in the simulator and with five games on the Thor, and the owner's report is open. Part 2, the [Textures tab](MILESTONE-8.md#textures-tab), is published since 2026-12-31. It was only tested in the simulator. [Milestone 12](MILESTONE-12.md), a new look for the menus, comes before Milestones 9 to 11. Its part 1 with a library like a 3DS is published since 2027-01-02. It was only tested in the simulator. Part 2, a quick page and states with names, is published since the same day, and it was only tested in the simulator too. See the latest entries below. Origin is https://github.com/aquabender/dsEmuRemastered.git and upstream is https://github.com/rafaelvcaetano/melonDS-android.git. [Part 3 of Milestone 8](MILESTONE-8.md#remastered-and-re-game), the letters Remastered and Re-Game, is published since 2027-01-02, and the owner's report on it is open.

## Starting point

- Android 2.0.1 at 5ec3648d68382dea9c17d6fbf02544e5c2c0afed
- melonDS-android-lib 654270ec019d7311366c5efc09bb1359e8c6223e
- faad2 2653c918d788c5dc83826c97aaa4de4dd8931a8b
- oboe a81bb9f87d4105b84b682685d3bfbb5beca371d1

Installed JDK 21, Android SDK 36, build tools 35 and 36, NDK 28.0.13004108 and CMake 3.22.1 in the parent workspace. The unchanged assembleGitHubProdDebug passed in 14m 48s for all three ABIs. A local comparison APK is outside Git. No Thor attached at setup.

## Trace

FrameRenderCoordinator coalesces queued requests and calls MelonEmulator.presentFrame once. Its callback hands the same texture to each EmulatorSurfaceView. DSRenderer samples separate LCD UVs into the rectangles from RuntimeLayoutView. ExternalPresentation is non-focusable. Its controls share the host MelonTouchHandler through TouchscreenInputHandler. Upstream drops CANCEL and uses the first eligible display. The default save preference permits writes beside ROMs.

The fork retains the shared texture path. Hardware acceptance remains open.

## Original homebrew

Built tools/panel-test with NDK clang for ARM7 and ARM9. Only source and instructions are tracked. The original ROM boots through the Android library on the baseline and the fork.

## Coexistence

Changed app/build.gradle.kts, launcher resources, manifest and save preferences. Debug ID io.github.aquabender.twinleaf.dev. JNI namespace retained. App-specific saves by default. The startup authority, launcher actions and ROM shortcuts already derive from the package.

## Routing and stylus

Added ThorPanels, ThorSettings and Stylus. TouchscreenInputHandler now uses LCD-local coordinates, handles history and cancellation, and can disable multi-pointer averaging. RuntimeLayoutView releases contacts before listener replacement.

## Gameplay integration

Implemented the pause menu preset, automatic Thor names, identification, saved panel characteristics, non-focusable presentation, swap and stacked fallback. See EmulatorActivity, RuntimeLayoutView, ExternalPresentation, SecondaryDisplaySelector and ThorIdentification. Test both launch directions on hardware.

## Controller and diagnostics

Added L3 pause and R3 swap defaults, D-pad key fallback to HAT bindings, and repeat suppression in InputProcessor. Debug PanelTestActivity uses separate moving diagnostics. ThorTest contains fixture, routing, fallback and release tests.

## Android 13 simulator pass

- 20f0b260 changed identity and save isolation. dd0e8b5d added a title banner after the upstream scanner rejected an empty banner offset.
- cd30f268 built after correcting the empty background to RuntimeBackground.None. All 18 JVM tests and 3 on-device migration tests passed. Installed alongside upstream. On the API 33 x86_64 AVD, used the folder picker to load the original homebrew. Confirmed R3, host drawing, D-pad movement, L3 pause, state creation and fallback with drawing retained.
- The initial Presentation showed a black peer. RuntimeLayoutView now prepares children before FrameLayout measures them. ExternalPresentation logs its actual LCD rectangles in debug builds. The next test confirmed the fix.
- Debug launcher showed two distinct moving patterns and remembered the pair after Android changed the peer ID. Diagnostic redraws may appear at different times on the virtual overlay.

## Presentation fix and launch direction

530bda7c3dcfbac6af17f23f54d531d70589fb15 fixed the black peer. APK signed with v2 and verified both ARM64 melonDS libraries. Android 13 x86_64 simulated gameplay showed different LCDs, simultaneous swipe and D-pad, swap, disconnect and reconnect with stroke retained, sleep/wake and slot 2 save/clear/load. The test program now carries a stroke counter between processors, preventing its line interpolator from joining rapid separate taps. Rebuilt the ROM and checked nine distinct dots.

A lower-host AVD launch exposed WindowManager.InvalidDisplayException for a Presentation on the Android default display. The stacked fallback worked. GameLaunch.kt, RomListActivity and RomDetailsActivity now select a suitable host before starting a session. This does not change the user's physical panel choice.

## Handoff

- APK source `b11b931435c445e89710af21c39f7a2c26fe70f5` on `thor-dual-screen`. Later documentation commits do not change the binary. Open the TwinleafDS checkout, not the parent workspace, for Git operations.
- Final build passed in 2m 51s. Verified v2 signature, both ARM64 melonDS libraries, 18 JVM tests and three on-device migration tests. Confirmed the same screen roles and stylus drawing after launching from either simulated panel. See [test evidence](TESTS.md).
- Build output `app/build/outputs/apk/gitHubProd/debug/app-gitHub-prod-debug.apk`. Identical local copy `../Milestone-1/Twinleaf-DS-debug.apk` with separate original homebrew and instructions. APK SHA-256 `5f868defd0c08adf0c41c1670f464eb822f92082fa4e6f5d0801be4f02dd17a8`.
- The Android 13 AVD is Twinleaf33. Set ANDROID_AVD_HOME to the absolute parent workspace avds folder and ANDROID_HOME to its sdk folder. Launch with `emulator -avd Twinleaf33 -no-snapshot -gpu swiftshader_indirect`. Rebuild the test ROM before using new states. Old slot files are local AVD test data.
- Next task is the physical Thor test sequence in TESTS.md. Confirm the panel names, gamepad positions, touch-up during swap, HDMI, reconnect, audio, battery saves, remapping, fast-forward and 60/120 Hz pacing. Direct external activity launches may fall back to stacked mode. No automatic incompatible-save detection was added. No Milestone 2 features are claimed.

## Milestone 2 · exact game profiles

The owner reported Twinleaf.nds working on the Thor and requested Milestone 2. The hardware matrix above remains open for checks not individually confirmed. Continue pushing on thor-dual-screen. M1 release files remain intact.

- Baseline 9cb9497f. Added profiles/GameProfile, ProfileStore, ProfileActivity, TwinUi, the manifest registration and emulator input integration. See [profile format and sample](profiles/README.md). Existing Kotlin views, Hilt, coroutines, serialization, shared preferences and pinned JNI/GL path remain in use.
- The debug and test APKs built. 23 JVM cases passed. On API 33 Twinleaf33 with overlay, selected the Touch Focus + stick preset in Panel Test, saved, force-stopped, relaunched through the library and observed the touchscreen on the host. Removing the profile restored Classic. Verified left-stick logic on JVM only.
- Next implement cursor and absolute pad behavior for the reserved control options, ruler calibration, grid and lower-panel menus. Keep Enhanced disabled until a verified rendering backend exists.

## Milestone 2 · pen tools and matched width

- After 02087690, connected right-stick cursor, configurable press and held lower-panel pad to PenTools, InputProcessor and the existing touch path. Added overlay drawing, cancellation and the two-panel ruler with stored width trim.
- Debug, instrumentation APK and 25 JVM tests passed. The two new tests cover pen ownership and trimmed bounds. Thumbstick ranges, trigger events and physical ruler alignment need Thor verification.
- Next connect a shared library selection to the lower display and move pause actions below the frozen upper frame.

## Milestone 2 · library

- Replaced configurable launcher rows with a responsive grid, original local icons or Twinleaf fallback, last-played dates and an OLED theme. LibraryPanels shares selection with the ViewModel, displays local state slots and exact profile status, and offers Play, Profile and Settings. Long-press or use a shoulder for details in single-screen mode. The shortcut picker retains its simple list.
- Build and 25 JVM tests passed. On API 33, Panel Test displayed slots 1 and 2 plus global defaults. The first D-pad press after touch initially went to Android focus. Fixed it by requesting focus on the card when switching sections. Retested R1, Right, A opening Profile, B returning, then A launching the game.
- Next put pause actions on the physical lower panel and verify controller and touch isolation.

## Milestone 2 · pause on the lower panel

- From 9abe2177, QuickMenu keeps the same pair of gameplay surfaces and reattaches to the host on display loss. Game exposes the core's available state and session actions. Tools opens Display, Profile for ROMs, Graphics, Sound, Controls and Settings. SettingsActivity reuses existing fragments. Pause releases held game buttons, blocks touches and consumes menu keys.
- Built debug and test APKs with 25 JVM cases passing. Twinleaf33 showed the frozen upper frame, lower menu, direct Graphics navigation and both rulers. Lower 98% produced 784 × 588 on the 800 × 600 peer. Cancel restored the full lower viewport. Tapped Resume below and drew a diagonal. Swapped, tried an opposite stroke while paused, changed sections and resumed with B. The touchscreen remained above with just the original diagonal.
- Next exercise Android pen events, finish validation and prepare the installable M2 checkpoint. Physical controls and alignment remain unverified.

## Milestone 2 · Android checks and launch handling

- Based on 39faf959, moved the ruler controls away from the hinge, made quick actions larger, armed steering after applying the swap and reused the primary-display launch decision for a known upper panel when opening the library from below. Added PenToolsTest for Android motion, ownership and cancellation.
- Final code build passed with 25 JVM and six API 33 instrumentation cases. Lower-panel launch restored the grid on the primary. Tested OLED and a file-picker round trip for panel-test.json. Enabled the cursor and pad as separate overrides. Holding an injected L2 during a swipe on display 2 drew on the upper LCD. Paused, removed the overlay and restored it as display 3. The menu moved to the host and returned with the same screenshot hash. Removing the profile restored Classic without losing the drawing.
- Next package the verified APK and record its source revision and device checklist.

## Milestone 2 · handoff for physical testing

- Installable source revision `9d29b21e52994400353410506b2dd90b6a730191` on `thor-dual-screen`. The later README, docs/profiles, docs/TESTS, docs/avd and progress changes only document the build. Baseline was `9cb9497f4a2ebd6da339668d1d97a0a6aacd1d09`. No native pins changed.
- Source checkpoints in order were 02087690 (profiles), cd1067d2 (pen and ruler), 9abe2177 (shared library), 39faf959 (pause and settings), 9d29b21e (launch routing, visual adjustments and device tests). See the [test report](TESTS.md) for coverage, hardware gaps and screenshots.
- Final debug and instrumentation APKs built in 1m 20s. Verified matching M1 signing certificate, v2 signature, both ARM64 emulator libraries, 25 JVM tests and six Android tests. The existing emulator install updated in place. The app ID is `io.github.aquabender.twinleaf.dev`.
- Verified copy `../Milestone-2/Twinleaf-DS-debug.apk` matches `app/build/outputs/apk/gitHubProd/debug/app-gitHub-prod-debug.apk` with SHA-256 `265d9eb965d51c9efaef56c121f6b7e1bc439012d01afc2ed852ea3bb39653fa`. The adjacent original Twinleaf.nds matches panel-test.json. Included START-HERE.txt, LICENSE and checksums. The GitHub release for M1 is unchanged.
- Next test this build on the physical Thor with Panel Test. Start with both launcher panels, stick neutral and finger priority, L2 pad release and the right-stick cursor. Record any axis mapping differences before tuning. Physical ruler alignment, multi-game focus, actual audio, saves and 60/120 Hz checks remain pending. Enhanced, widescreen and visual packs are outside the active backend. No commercial game tests have been run.

## Milestone 3 · repeatable reference scene

The owner reported M2 working on the Thor and asked to proceed. Specific hardware measurements still need device data. Started from 2b9b1948 with the existing Android and JNI pins. The native GL renderer accepts 1× through 8× scaling and requires GLES 3.2. Twinleaf33 offers 3.0, so hardware scaling tests remain pending.

- Added tools/panel-test/prism.c, an optional --prism target in build.py and pace.py. The original Panel Test digest is unchanged. Prism.nds SHA-256 is 3c38fc4632d05f395af17b3383bac0450cb3f7b96119e073a599789c4532dd59.
- Booted the real DS homebrew on the verified M2 APK. DS X changed the frame and DS A reproduced the [original frame](avd/prism-m2.png) byte-for-byte. A 20 s rotating run on the software GLES AVD gave mean presentation intervals of 27.63 ms host and 27.60 ms peer, p95 37.22 and 37.21 ms. These figures do not predict Thor performance.
- Next integrate safe per-game rendering choices and instant Original mode. Retain sharp lower-panel text when filtering the other LCD. No commercial test content or patches.

## Milestone 3 · per-game 3D scale and final sampling

- From 6a8e46c1, added GraphicsChoice and optional v2 profile fields, expanded ProfileActivity and the JSON schema, and added docs/profiles/prism.json. AndroidEmulatorManager uses the existing native settings update. Software remains native resolution. GLES 3.2 gates 1×–8× GL. The session-only Original switch temporarily selects software and nearest filtering on both LCDs.
- Added Graphics to the lower pause menu. DSRenderer selects a pass per logical LCD. Linear and Sharp sample the actual texture dimensions and clamp to the current LCD. Sharp keeps texel interiors solid with an approximately one-output-pixel transition. Full global video preferences remain available.
- APK and instrumentation APK built. 29 JVM tests passed. On Twinleaf33 the existing and new unfiltered captures matched. Tested Nearest, Linear and Sharp with real DS geometry in Prism Ridge. Original restored the M2 screenshot pixel for pixel and Use profile restored Sharp. Each 20 s run is a simulator sample, never a Thor benchmark.
- Next check mixed filtering and swaps, add synthetic GLES guard-band tests and prepare a hardware measurement view for the Thor.

## Milestone 3 · measurement and display checks

- After 303fc1bb, FrameRenderCoordinator records a bounded window of 240 valid render callbacks in FrameSamples. The Graphics tab shows configured scale, most recent emulator FPS and CPU submission p95 for the active surfaces. Values include swaps, not physical input response or scanout. Tools retains Global video for the existing settings.
- Built the debug and Android test APKs in 1m 57s. 30 JVM and eight Android tests passed. LcdSamplingTest renders synthetic striped textures with guard rows in a real GLES pbuffer at native and double texture sizes. The checks exercise separate filter choices, swapped positions and LCD boundary isolation. They do not run native scaled 3D.
- On the final build, imported prism.json via the Android picker. The unsupported scale stayed inactive on ES 3.0 and the filters matched the mixed reference byte-for-byte. The display showed 1× software, emulated FPS and a submission sample. Next record the final package and remaining Thor checks.

## Milestone 3 · graphics preview handoff

- The tested APK comes from `eea54875d6c5b4c52e87d056b1a5ad0d9e160053` on `thor-dual-screen`. Earlier checkpoints 6a8e46c1 and 303fc1bb added the homebrew fixture and graphics controls. Subsequent sampler and documentation edits do not affect the APK.
- Verified the local bundle in `../Milestone-3/`. It contains Twinleaf-DS-debug.apk, Prism.nds, prism.json, SHA256.txt, START-HERE.txt and LICENSE. The app ID is `io.github.aquabender.twinleaf.dev`. The APK digest is `e89626fac47f23c140daed55968c752ab70b2bf0d640c8b28d1666480e25d98b`. The APK matches the Gradle output and the installed Twinleaf33 copy. The ROM digest matches the profile and installed ROM. No rebuild was needed.
- Recovered the uncommitted pacing tool changes, README files, test report and four new screenshots. The last sampler change retries temporary ADB failures and requires overlap between successive frame histories on both displays. A simulated transient failure recovered, and a mock gap was rejected. The original long-run terminal output was unavailable. Cold boot reproduced the mixed-filter capture exactly before repeating that measurement.
- The [90-second run](avd/prism-90s.txt) finished on the final APK using Sharp above and Nearest below at 1× software. Host and peer mean presentation intervals were 18.70 and 18.41 ms. See [test evidence](TESTS.md) for scope and the [pause readout](avd/prism-90s.png). The sampler, setup notes and evidence are now ready for the next session.
- Next check the same Prism Ridge scene on the Thor with Original, 1× GL and 2× GL before increasing the scale. Record both LCDs, input response, sustained pacing, temperature and memory. The AVD supports ES 3.0 only. The native ES 3.2 scaling path and physical latency remain unverified. Widescreen, asset packs, model changes, lighting and interpolation remain pending.

## Milestone 3 part 2 · Prism Horizon

- The Thor owner reported the graphics preview working. No new on-device performance numbers were supplied.
- Added a separate --wide homebrew target. Prism Horizon (TLWE, revision 0) draws beacons outside the classic clip planes, accepts a one-frame camera reply in its own reserved word, and keeps its touch chart live. Start and Select exercise fixed-aspect menu and shot modes.
- Fixed a freestanding ARM9 link failure for __aeabi_idiv with fixed-point chart conversion. NDK r28 built Horizon.nds (c949c50b0bfb2d9f6130bbf9260354126089b4d06eecd8effa1176b7911eb6a7). Rebuilt Prism.nds still matches the graphics preview. Next connect the exact-build camera rule and test the Android compositor.

## Milestone 3 part 2 · lower map correction

- Booted Horizon on the previous M3 APK in a 1280×720 + 800×600 Android 13 setup. The lower map was partly erased during scanout. Replaced full per-frame clears with a static grid and a nine-pixel-square reticle repair. Repeated the launch and verified the complete grid and centered reticle in Classic.
- Superseding test build SHA-256 is 914b7f508b15a0485cc98f56e4fbffd745a8ed4fa0b905af473339cce4adc183. The matching profile selects 2× GL where available, Sharp above and Nearest below. Use the new Horizon.nds with horizon.json. The earlier Prism Ridge pair remains independent.

## Milestone 3 part 2 · verified projection and compositor

- The first Android import enabled filtering while the test stayed in Classic. The pinned core runs its conditional codes at the ARM7 vblank interrupt. Enabled and acknowledged that interrupt in Horizon only, then sampled the one-frame reply at scanline 193. The final Horizon.nds is 116884c75cf3c23593f0a325687c6b27ba892b296bc8a0f8d3ffdd103c65ee94. Ignore both earlier Horizon digests. Prism Ridge and Panel Test remain byte-identical to their previous builds.
- Added exact cameraRule validation, Graphics camera control and Original bypass. MelonDSAndroidJNI.cpp queues code list changes for the emulation thread and replies only to the fixture's ready word. DSRenderer selects the alternate top viewport using the HUD on the presented texture. Other ROMs have no camera option. No core submodule or build tool changes.
- The first APK rejected the later fixture and hid Camera. The corrected APK and Android test APK built in 1m 30s. All 34 JVM tests passed. On API 33 imported the final JSON, saw both beacons, observed Start and Select return to 4:3, and reproduced the wide frame exactly after the shot and reset. Pen drags moved the crystal into both side regions across R3 swaps.
- Next collect paired presentation samples, rerun instrumentation, package the verified build and record device checks.

## Milestone 3 part 2 · widescreen preview handoff

- Source `675812abde44f7a83bebb3c0a2d986757b87fbc5` on thor-dual-screen. See [the test report](TESTS.md#milestone-3-part-2--prism-horizon), [profile and projection protocol](profiles/README.md#prism-horizon) and [setup](../README.md#milestone-3-part-2--widescreen). The local bundle at `../Milestone-3-Part-2/` includes the debug APK, Horizon.nds, horizon.json, SHA256.txt, START-HERE.txt and LICENSE. No new GitHub release was published.
- APK SHA-256 `3dd1547a27210c92c0180109682418e93f423b7669e7fd48b3d22af5f385ac4b`. Verified v2 signing, the previous debug certificate, package `io.github.aquabender.twinleaf.dev`, arm64-v8a libraries and matching APK, ROM and profile hashes on Twinleaf33. Final run passed 34 JVM and eight instrumentation tests. Cold launch, Original and Use profile restored reference frames byte-for-byte. The virtual display reconnected after stacked fallback. Prism Ridge still reproduced its mixed-filter reference exactly. AVD overrides restored and emulator stopped. Local logs and additional captures are in `../local-build/horizon-validation/`.
- Host mean interval in the 45-second simulated rotation samples was 20.13 ms Classic and 28.02 / 26.20 ms wide. The simulated GPU was slower in wide mode. Only Horizon supports the projection. Physical Thor, ES 3.2 3D, sustained heat and physical latency remain open.
- Next validate the new pair on the Thor. Start at 1× GL and compare Camera settings with matching filters, then check 2× GL and both displays. Keep the fixture and fingerprint coupled. No third-party camera patches, packs, replacement models or frame interpolation were added.

## Milestone 3 part 2 · confirmed on the Thor

- On 2026-12-25 the owner reported that all seven checks for the widescreen build passed on their Thor, including OpenGL 2× in the Graphics tab. See [the itemized report](TESTS.md#thor-verification). No measurements were supplied. The build had already been published as the twinleaf-m3-part2-debug prerelease.
- Correction to earlier entries. Twinleaf33 is not limited to ES 3.0. That came from launching with software GLES. With `-gpu host` it exposes ES 3.1 on this PC. All 12 of the core's GL programs link there once the shader header says 310 es, and the 3D framebuffer is complete. The emulator's driver does not implement glColorMaski, which is one of only two calls in the GL renderer newer than ES 3.1. Guest ANGLE does not start on this image.
- Next is part 3. Begin with a textured homebrew scene, then texture replacement in the GL renderer.

## Milestone 3 part 3 · Prism Gallery

- 578c5593 adds a textured homebrew scene, Gallery.nds (TLTE, revision 0, SHA-256 `88ef3ddfafaa9f712cd08cdded291f63f3acd1383e26b7bbfb5a030c51fdf208`). Its room uses all seven DS texture formats, with repeating, mirrored, cutout, translucent and compressed art. One texture appears in three palettes. The other LCD has proportional, wrapped text. Move rewrites all art at other video memory addresses, so a pack that matched by address would fail visibly.
- All art is original and generated by `gallery_art.py`, which also builds the matching pack. Three things are left out of the pack on purpose to show the fallback.

## Milestone 3 part 3 · project copies of the OpenGL renderer

- 2a39cfaf builds the core's GPU3D_OpenGL.cpp and GPU_OpenGL.cpp from copies in `app/src/main/cpp/renderer/`. CMake swaps them in, so the submodule stays at 654270ec without changes.
- The copies also run on OpenGL ES 3.1. The simulator can therefore draw scaled DS 3D for the first time. The settings now ask for ES 3.1 instead of 3.2.

## Milestone 3 part 3 · texture replacement

- 4bf718b3 identifies each DS texture by a hash of its texels and of the palette colors it uses. Hashes are refreshed only when that part of video memory changes. Loader threads decode an image when the game first shows it.
- Replaced polygons sample the pack image in the fragment shader. DS lighting, blending, fog and polygon order stay as they were. Without a pack the renderer uses the core's own shaders.

## Milestone 3 part 3 · pack import

- 9add0137 adds import, choice and removal of packs to the game profile, and pack switching to the Graphics tab. A pack is copied into app storage only after all of it passed the checks.
- Android decodes a damaged PNG into a partly transparent picture, which made whole walls disappear. Import now verifies the checksum of every PNG chunk, and the loader refuses pictures that do not decode completely.
- The last row of the pause menu no longer stretches when it is short. That also affected Prism Horizon in part 2.

## Milestone 3 part 3 · redrawn letters

- f6a27eeb finds a pack's glyphs on the finished 2D picture, paints them over with the background around them and draws the HD letters in the same place and color. GlyphFinder.cpp has no OpenGL in it and is tested by itself with `tools/packs/test_glyphs.py`.
- The final compositing shader now uses high precision, with or without a pack. Captures without a pack did not change by a single pixel. With a pack, 3D keeps eight bits per channel instead of six, so smooth art does not show bands.

## Milestone 3 part 3 · HD pack preview

- Source f6a27eeb. The local bundle at `../Milestone-3-Part-3/` has the debug APK, Gallery.nds, prism-gallery-hd.zip, gallery.json, START-HERE.txt, SHA256.txt and LICENSE. Published on 2026-12-25 at the owner's request as the pre-release [twinleaf-m3-part3-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m3-part3-debug), tagged at ef7b6d8c.
- All 41 JVM tests and eight instrumentation tests passed. See [the test report](TESTS.md#milestone-3-part-3--hd-packs) for the simulator checks and [the pack guide](packs/README.md) for the format.
- Next the owner checks the build on the Thor. The app cannot list a game's texture ids yet, so making a pack for a game needs its texture data from elsewhere. Model changes, lighting and interpolation have not been started.

## Milestone 3 part 3 · confirmed on the Thor

- On 2026-12-25 the owner reported that the pack imported and that everything seems to be working fine on their Thor. See [the report](TESTS.md#thor-verification-1). No measurements were supplied.
- They first picked the zip under Import profile, which refused it with "Profile exceeds 16 KiB". HD pack → Import zip is the right button. A change that let both buttons take either file was dropped at the owner's request.

## Milestone 4 · widescreen for commercial games (planned)

- Added on 2026-12-25 at the owner's request, to be built in a later commit. Nothing is implemented yet. [The plan](MILESTONE-4.md) has the rules, steps and acceptance checks.
- It rests on a review of 542 published patches for 200 games. 399 of them only check and replace values, and 16:9 can be calculated for 365 of those. No patch and no commercial game has been run here.

## Milestone 4 · started

- The owner asked for this milestone next and chose to have the patches built into the app.
- **Step 1, test scene: done.** `tools/panel-test/road.c` is Prism Road, an original homebrew that behaves like a commercial game and knows nothing about the emulator. Its camera ratio is the number `1555` in main memory. The projection and the visibility test both use it. Two pairs of beacons stand outside the 4:3 view, one for 16:10 and one for 16:9. It also has a 2D HUD, a flat 2D menu (Start) and a film scene with its own ratio (Select).
- `python tools/panel-test/build.py --road` builds `Road.nds` and prints its patch from the linker map. The other four test games are byte-identical to before.

- **Step 2, patch runner: done.** `renderer/Widescreen.cpp` checks and writes the game's numbers at every vblank, the moment for which the published patches were made. A group of numbers is only written while all of them have a known value. Turning the feature off writes the originals back. A saved state always contains the originals.
- `renderer/ViewShape.cpp` measures every picture. The projection matrix and the viewport say how much wider than 4:3 it was drawn. The screen will follow this measurement and not the patch. That replaces the manual 4:3 switch in the plan, because menus, film scenes and unpatched cameras are recognized by themselves.
- The core stays unmodified. CMake builds `GPU3D.cpp` and `FrameQueue.cpp` from copies with three added lines, and stops if the text around them ever changes.
- `python -B tools/widescreen/test_widescreen.py` runs 139 checks in the simulator without a game or OpenGL. Five deliberately broken copies all failed them. With the feature off, all five test games are pixel-identical to the previous build in software and at 4× OpenGL.

- **Steps 3 and 5, wide picture and setting: done.** Every frame carries its measured shape to the display, which picks the 4:3, 16:10 or 16:9 rectangle for the upper LCD. The touch LCD and its mapping stay 4:3. The new profile field `widescreen` is Off, 16:10 or 16:9. It is off by default, off in Original and off in RetroAchievements hardcore mode. The Graphics tab offers it for games in the patch list and shows what it is doing.
- `assets/widescreen.txt` is the patch list. It names a version by game code and header checksum and gives every address with its original, 16:10 and 16:9 value. A damaged line counts as no patch.
- On a 1920 by 1080 simulator screen, Prism Road is 1440, 1728 and 1920 pixels wide at 4:3, 16:10 and 16:9. Its sun is a circle of 283 pixels in all three. The first pair of beacons appears at 16:10 and the second at 16:9. The menu and the film scene are shown at 4:3 by themselves. Original puts 1.333 back into the game, and Use profile returns to 1.778.

- **Step 4, patches: done.** `tools/widescreen/convert.py` converts the published patches from the pinned commit of TWiLight Menu++. 337 versions of 124 games are in the list, 323 of them with 16:9. The converter runs every published patch and its converted line on the same memory and stops if they differ. No commercial game has been run.
- Left out are 37 patches for any version, 24 that swap the two screens and 144 that need more than checking and replacing numbers. [The guide](WIDESCREEN.md) lists every supported game and explains how to find out the version of a copy.
- Prism Road now keeps its ratio in two places, in the middle of its program and in its data, like many commercial games. It works with the JIT recompiler on and off, and the pictures are identical.

- **Step 6, checks and package: done.** The [test report](TESTS.md#milestone-4--widescreen-for-commercial-games) has every result. The debug APK for all three processor types is built from 7b470fcb with the unchanged signing key and installs over the part 3 release. The local package is `../Milestone-4/` with the APK, Road.nds, a short guide and checksums.
- At the owner's request the build was published on 2026-12-25 as the pre-release [twinleaf-m4-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m4-debug), tagged at 1e69bd98.
- Open: the owner's check on the Thor, with Prism Road and at least two of their own games. Until then every commercial game counts as unverified.
- **Next task:** act on that report. For a game without a patch for the owner's version, the profile editor shows the version code, and a line for it can be added in `tools/widescreen/convert.py`. After that, the remaining Milestone 3 topics are texture capture for HD packs, model smoothing, lighting and frame interpolation.

## Milestone 5 · widescreen without a patch

The owner asked for widescreen in games without a published patch, such as Phantom Hourglass, and approved the plan on 2026-12-25. [MILESTONE-5.md](MILESTONE-5.md) has the goal, the rules, the steps and the checks. The emulator draws the 3D view 342 pixels wide and keeps the game's own 256 pixels in the middle, on whichever LCD shows the 3D world.

- **Step 1, test scene: done.** `tools/panel-test/isle.c` is Prism Isle, an original homebrew with its 3D world on the touch LCD. It has no number that a patch could change. It covers what a wider view has to cope with: a HUD at the border, skies and fades that are one flat 3D picture, 2D effects, three ways to leave out hidden objects, a flat page, a small second viewport, and 3D on both LCDs with display capture. `python tools/panel-test/build.py --isle` builds it. The other five test games are byte-identical to before.

- **Steps 2 to 5, a wider picture for any game: working in the simulator.** The Widescreen setting has a new choice, **Wide 3D**, for every game. It is off by default, off in Original and off in hardcore mode, and it switches to the OpenGL renderer when needed.
  - `renderer/WideGeometry.cpp` moves the hardware's cut outwards by 43 DS pixels on each side. The idea of squeezing X before the cut comes from [WideMelon](https://github.com/pruefsumme/widemelon). A flat 3D picture as wide as the LCD, like a sky or a fade, is stretched to the new edges. Other flat pictures, like a health bar, are cut as usual.
  - `renderer/WideView.cpp` connects it to the core. Polygons that lie only beside the LCD use the memory that the LCD leaves over and cost the game no time.
  - `renderer/SideCompositor.cpp` draws the frame when it has sides. Fades, tints, brightness and windows of the 2D engine go on beside the LCD. With 3D on both LCDs it keeps the sides of each picture for the frame in between, so they do not flicker. The sides close in menus.
  - `DSRenderer.kt` leaves both LCDs where they are and lets the picture go on beside them where the panel has room. A touch that starts there acts at the edge of the LCD.
  - If the picture with the 3D world is on the lower panel, the Graphics tab says that R3 brings it to the upper one.
- In Prism Isle all views, effects, ways to leave out objects, the menu and 3D on both LCDs look right at 1×, 2×, 4× and 8× and with every filter. Gems are picked exactly. The other LCD is identical to 4:3. In the 3D picture, surfaces that the old border used to cut are shaded slightly differently, because they are now split into other triangles.
- With the feature off, ten pictures of the other test games are identical to Milestone 4. 24,929 native checks and 53 JVM tests pass. The new shaders compile as OpenGL ES 3.1 and 3.2.
- **Fixed on the way:** settings that reached the core during its first frame were lost, so now and then a game started at 1× without its profile. This is older than Milestone 5. New settings now wait for the emulator thread. With that order forced, the old code lost the profile in 4 of 4 starts and the new code in none of 4.

- **Checks and package: done.** The [test report](TESTS.md#milestone-5--widescreen-without-a-patch) has every result. The debug APK for all three processor types is built from 1de77637 with the unchanged signing key and installs over Milestone 4. The local package is `../Milestone-5/` with the APK, Isle.nds, a short guide and checksums.
  - Prism Isle now measures depth the same way in every view. Before, its second screen lost the sun and the tops of the trees when both screens showed 3D. That was a mistake in the scene and not in the app.
  - The Graphics tab has its own text for a single display without room at the sides.
- Limits: a game can leave out what lies beside the LCD, and then it is missing there. A sky made of several flat pieces is not stretched to the new edges. A game that only shows a stored copy of its 3D picture stays 4:3. Fully 2D games gain nothing.
- At the owner's request the build was published on 2026-12-25 as the pre-release [twinleaf-m5-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-debug), tagged at b21ecab7.

### Update 1 · Phantom Hourglass

On 2026-12-26 the owner reported from their Thor that Wide 3D is quite buggy in Phantom Hourglass: the sides are wrong on land, and the game is fine with widescreen off. They put their own copy of the USA version into a folder outside of the repository, for tests in the simulator only.

- **Faults found:** cut or missing bushes, film scenes at 4:3, text boxes repeated at the sides, bright sides while the picture closes in a circle, smeared story pages, and black stripes beside the map. [MILESTONE-5.md](MILESTONE-5.md#update-1) has the reasons.
- **65e669a1** fixes most of them. `WideGeometry.cpp` looks at the projection of a scene to tell sprites from the display, and works out where the view ends if flat pictures hide a border. `WideView.cpp` finds out whether a flat picture is a sky behind the world. `SideLines.cpp` looks past up to four hidden pixels and ends text boxes.
- **216c84a3** handles a circle that touches only one border. A recorder for tests went into this commit by mistake, and the commit does not build. **c67606f5** takes it out again.
- **1cd3baee** keeps the world beside the map.
- **8a7058aa** puts all of this into Prism Isle as six effects and a view, and adds `tools/widescreen/scene_test.py`, which plays them in the simulator and checks the sides. The published build fails eight of its ten checks. The new build passes all of them.
- 25,682 native checks, 53 JVM tests and eight instrumentation tests pass. Of 39 copies with a deliberate mistake all fail. Older scenes, filters, states, rewind and the speed are as before. See the [test report](TESTS.md#milestone-5-update-1--phantom-hourglass).
- No numbers for this one game were needed, so other games gain from the fixes too.
- The debug APK for all three processor types is built from abe10a44. The local package is `../Milestone-5-update-1/`. The owner approved it, and it was published on 2026-12-26 as [twinleaf-m5-update-1-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-update-1-debug). The public files are byte-identical to the tested ones.
- On 2026-12-26 the owner reported from their Thor that the sides are right on land. See [the report](TESTS.md#thor-verification-4). The Temple of the Ocean King, other islands and the sea are still open.
- **When the report comes:** if something is wrong in a later place, ask for a copy of the save file. If a game leaves out too much at the sides, look for the camera number in the owner's own copy, as in the patches of Milestone 4.

### Update 2 · Animal Crossing

On 2026-12-26 the owner asked for tests of Wide 3D with more games that have no patch. They put their own copy of Animal Crossing: Wild World (USA, Rev 1) into the folder outside of the repository, for tests in the simulator only. The work was done on 2026-12-27, after part 2 of Milestone 6.

- **Faults found:** the sides flashed when the map or the pockets opened, the world stood beside the black corners of a closing circle, a bookcase was cut at the old border in a dark room, and a bright wedge of a wall was left over. The last fault also took away shadows in Phantom Hourglass. [MILESTONE-5.md](MILESTONE-5.md#update-2) has the reasons.
- **ee62304c** closes the sides behind a menu that covers the LCD, and opens them for the smallest thing in a black scene. One added line in the copy of `GPU2D_Soft.cpp` marks where a window hides the 3D layer.
- **30e544f2** works out a closing circle from its arcs on the LCD, `EndCircle` in `SideLines.cpp`, and lets it go on beside it. **76e03c79** takes a small notch out of its edge.
- **7948412d** keeps this rule away from the text boxes of film scenes. Their round corners fit a circle, so the sides flickered in Phantom Hourglass. Single pictures of the 31 saved places had not shown it before. A build with a log of every change at the sides then went through all places, the first film, walks, doors and menus of both games, 23,340 pictures, and found no flicker any more. Nothing with this fault was published.
- **2457f0c1** gives the OpenGL renderer the margin that the DS has for surfaces at the same depth, `WithMargin` in `GPU3D_OpenGL.cpp`. The core of melonDS has the same fault. This one also shows with widescreen off.
- Prism Isle has two new effects and a new view for this, and `tools/widescreen/scene_test.py` six new checks. The published build fails these six. The new build passes all 16.
- 139, 90,750 and 86 native checks, 59 JVM tests, eight instrumentation tests, 46 checks of the menu and 58 of going on pass. 31 saved places in Phantom Hourglass and 29 in Animal Crossing are right. See the [test report](TESTS.md#milestone-5-update-2--animal-crossing).
- The debug APK for all three processor types is built from 7948412d with the unchanged signing key and installs over part 2 of Milestone 6. The local package is `../Milestone-5-update-2/`. The owner approved it, and it was published on 2026-12-27 as [twinleaf-m5-update-2-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-update-2-debug), tagged at 7f87cf84. The public files are byte-identical to the tested ones.
- On 2026-12-27 the owner tried it on their Thor with a [list of eleven checks](TESTS.md#thor-verification-7). Everything was good except for two faults with Phantom Hourglass, see update 3 below and [part 2 of Milestone 6](#milestone-6--one-menu-for-everything). No measurements were supplied.

### Update 3 · what a game leaves out

On 2026-12-27 the owner tried update 2 on their Thor. In Phantom Hourglass bushes and trees still disappear at certain positions.

- **Reason:** the game leaves out what lies outside of its own 4:3 view, so the emulator never gets it. Characters and things go through a test against the four sides of the view, and the map is only drawn one square beyond the old picture.
- The app moves both limits outwards while Wide 3D is on, with the patch runner of Milestone 4. The numbers are in the new list `app/src/main/assets/wide3d.txt`, one line per version of a game. `Widescreen.kt` reads it, `GraphicsChoice` uses it only with Wide 3D, and `Widescreen.cpp` now also runs with numbers that do not change the shape of the picture.
- The way works for any game, the numbers only for one version. Phantom Hourglass (USA) is the only commercial game on the list.
- A log of every polygon in four walks, 840 pictures: before, trees, bushes and an animal came and went beside the LCD in three of them. Now nothing does, except where the game changes to another part of the island, and there the picture is black. The same holds for eight more places. No picture reaches the 2,048 polygons of the DS, and the game runs at the same pace.
- Prism Isle has a fourth choice for what it leaves out, with a limit that is on the list. `tools/widescreen/scene_test.py` has three new checks for it. Update 2 fails one of them, the new build passes all 19. 145 native checks and 14 JVM tests of the lists pass.
- 61 saved places in Phantom Hourglass and 28 in Animal Crossing look as in update 2, apart from what the game now sends in addition. A log of every change at the sides, in 92 places, in walks and through the first film, shows no flicker. See the [test report](TESTS.md#milestone-5-update-3--a-lost-place-and-missing-trees).
- The debug APK for all three processor types is built from 3ac0ad51 with the unchanged signing key and installs over update 2. It also has the fix for a [place that was lost](#milestone-6--one-menu-for-everything). All 62 JVM tests, 15 instrumentation tests, 46 checks of the menu and 70 of going on pass. The local package is `../Milestone-5-update-3/`. The owner approved it, and it was published on 2026-12-27 as [twinleaf-m5-update-3-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-update-3-debug), tagged at 8854892e. The public files are byte-identical to the tested ones. The owner confirmed it on their Thor on 2026-12-28.

## Milestone 6 · one menu for everything

On 2026-12-26 the owner asked for the look and the features of a [video](https://www.youtube.com/watch?v=MwtOv53ZTH8) about another DS emulator. [MILESTONE-6.md](MILESTONE-6.md) lists what it shows, what exists already, the rules and the order of the work. The remaining Milestone 3 topics are part of that order.

- **Steps 1 to 3: done and tested in the simulator.** One menu with nine tabs replaces the quick menu and its lists. It opens on the lower panel, and the game stays visible above.
  - `ui/menu/` holds the parts: rows, pills, switches, sliders, the tabs, the bar with the game, and the logic of the pad. `ui/emulator/EmulatorMenu.kt` says what is on each tab. The host window still receives all keys, so the menu keeps its own place for the pad.
  - A paused game can draw a few frames. `MelonEmulator.drawWhilePaused` does that after a change of the graphics, a pack or a setting, and for the picture of a new state.
  - States can be saved, loaded and deleted without leaving the menu. The last played games can be started from it.
  - The profile page stayed for games that are not running, until step 5 gave the library the same tabs.
- **d07cdf5c fixes the sound after a new volume.** In Milestone 5 and its update 1, a new volume or sound delay during a game leaves the game silent until the next pause. Nobody had reported it. It came with a change in Milestone 5 that applies settings on the emulator thread.
- `tools/menu/menu_test.py` uses the menu with keys, touch and a virtual gamepad and checks files, picture and sound, 46 checks in all. While it was written, it found five faults: the picture for the stick was never shown, a button that asked a question moved over the next one, the first press of the cross after a touch was lost, an empty rewind list was only a dark picture, and the second panel did not come back after playing on one. All are fixed.
- Older tests pass as before. See the [test report](TESTS.md#milestone-6-part-1--one-menu-with-tabs).
- The debug APK for all three processor types is built from 224dc764 with the unchanged signing key and installs over update 1. The local package is `../Milestone-6-part-1/`. The owner approved it, and it was published on 2026-12-26 as [twinleaf-m6-part-1-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-1-debug). The public files are byte-identical to the tested ones.
- On 2026-12-26 the owner reported that every check they were asked for passed on their Thor: text size, buttons, touch, states, sound after a new volume, changes at once, and sleep with the menu open. See [the report](TESTS.md#thor-verification-5). No measurements were supplied. They asked for step 4 next.
- **Step 4: done, and confirmed on the Thor except for one fault, see below.** A game goes on where it was left. [MILESTONE-6.md](MILESTONE-6.md#continue-where-you-left-off) says how it works.
  - **35872f3c** saves the place and goes on from it. `StateFit.cpp` decides whether a state still belongs to the loaded game. The question about a changed save file, the switch in the System tab, the card in the States tab and the date in the library belong to it.
  - **de87488d** keeps the place when the app is swiped away. It also fixes a crash that the published builds have: some launchers clear the app before they start a game. If another game was still open, two games ran in the one emulator.
  - **646b6529** writes the save file as soon as the game leaves the screen. The published builds lose a save if the app is swiped away within a second or two after it.
  - **65cf159e** fixes a black screen after a game has switched the DS off. The app dropped the message about it in 6 of 34 tries with the published part 1. The fault is older than this project. Vibration and achievements use the same way.
  - `tools/states/test_states.py` (86 checks) and `tools/states/resume_test.py` (58 checks, for two kinds of save folders) are new. All older tests pass as before. See the [test report](TESTS.md#milestone-6-part-2--a-game-goes-on-where-it-was-left).
  - The debug APK for all three processor types is built from 65cf159e with the unchanged signing key and installs over part 1. The local package is `../Milestone-6-part-2/`. The owner approved it, and it was published on 2026-12-26 as [twinleaf-m6-part-2-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-2-debug), tagged at d6d36225. The public files are byte-identical to the tested ones.
- On 2026-12-26 the owner asked whether RetroAchievements works, also with Wide 3D. It does in casual mode, as a [check with a stand-in for the server](TESTS.md#retroachievements) shows. Hardcore mode has to stay off, because RetroAchievements has not approved this app. The app should also get a name of its own there and lose the hardcore switch. That is not done yet.
- On 2026-12-27 the owner tried update 2 of Milestone 5 on their Thor, which has part 2 of this milestone in it. They had a [list of eleven checks](TESTS.md#thor-verification-7). Two things were wrong, bushes and trees in Phantom Hourglass, see [update 3](#update-3--what-a-game-leaves-out), and going on with this game: "it says could not be continued from where I left off but then I closed and reopened it and it worked from where I had just closed it, the save state worked though." They wrote "Everything else is good". No measurements were supplied.
- **The place of a game is not lost any more when the app is ended.** Two weak points lead to exactly this message, and the simulator shows both. Which one it was on the Thor cannot be told from here:
  - The new state was written over the old one. If the app was ended in between, both were gone. Now the state first goes to the app's own storage and replaces the one before only when it is complete. From there it is copied to the folder of the states (`FileSystemSaveStatesRepository`, `saveRomLeftOffState` and `deliverRomLeftOffState`). Stop does not wait for the copy, so a slow memory card does not make it slower.
  - If the app was ended within three seconds after a game went on, the next start refused a good place. Now only a real crash counts, which Android 11 and later report, and the app asks instead of deciding by itself (`impl/system/CrashWatch.kt`).
  - `tools/states/resume_test.py` has two new parts. One ends the app at twelve moments while it saves, and no place gets lost. With update 2 the file was cut off and the place lost when the app was ended 0.065 to 0.075 seconds after Home. `LeftOffStateTest` has seven checks of the storage on the device.
  - A test build with a slow folder showed that Stop waited for it. 3ac0ad51 ends the game as soon as the place is in the app's own storage.
- On 2026-12-28 the owner asked for step 5 and wanted the work to stop after it.
- **Step 5: done and tested in the simulator.** The library shows every game as a card, and the tabs of the chosen card are those of a running game. [MILESTONE-6.md](MILESTONE-6.md#library) says how it works.
  - **b2702c00** has all of it. `ui/menu/GameMenu.kt` holds the pages that a running game and the library share. `EmulatorMenu.kt` adds what only a running game has, and `ui/romlist/LibraryMenu.kt` what only the library has. `LibraryPanels.kt` decides where the tabs are and who gets the pad, `LibraryCards.kt` fills the cards, and `LibraryGrid.kt` keeps the pad on the chosen one.
  - A game can start at one of its states or from its beginning, for one start only (`EmulatorActivity.KEY_START`). It is forgotten as soon as the game runs. If the state does not work, the game does not start at all, so the place where it was left stays.
  - The hash of a game file is only read when the pad or a finger gets to the tabs. `ProfileStore` remembers it as long as the app runs and the file stays the same.
  - What comes back from another screen, such as a chosen zip file, reaches the right game even if Android has ended the app in the meantime.
  - The profile page (`ProfileActivity`) and the settings behind the gear of a game are gone. The gear's page only shows the achievements now.
  - **12eee9b9** writes the list of games safely. It holds all names and settings, and it was emptied before it was written again.
  - Four more older faults showed up and are fixed: sorting by last played could crash the app with 32 or more games, the direction of the order was stored wrongly, Refresh kept games whose files are gone, and the search did not find "Café" with "Cafe".
  - **e26e9482** and **ead0202a** add `tools/menu/library_test.py` with 92 checks in thirteen parts. All older tests pass as before. See the [test report](TESTS.md#milestone-6-part-3--the-library).
  - The debug APK for all three processor types is built from 12eee9b9 with the unchanged signing key and installs over update 3. The local package is `../Milestone-6-part-3/`. The owner approved it, and it was published on 2026-12-28 as [twinleaf-m6-part-3-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-3-debug), tagged at 4c2b188f. The public files are byte-identical to the tested ones.
- On 2026-12-28 the owner reported from their Thor: "the fixes are fine and the tests for the latest release are fine". That is update 3 of Milestone 5 and the library. They supplied no measurements. They also asked for step 6 and want the work to stop after it.
- **Step 6: done and tested in the simulator.** Both screens can share one panel in three ways, and the menu is beside the game there. [MILESTONE-6.md](MILESTONE-6.md#one-panel) says how it works.
  - **4e788b9d** has most of it. `impl/layout/OnePanel.kt` decides where both LCDs are. Its class `Turn` brings pictures, touches, sticks and the cross onto a turned panel and back. `DSRenderer.kt` draws turned pictures, the small LCD on top of the large one, and the picture of the whole panel in a part of it while the menu is open. `ui/menu/Split.kt` divides the panel between the menu and that picture.
  - Arrangement, gap, size and corner are settings for all games (`ThorSettings.one`). Which screen is large and the turn belong to a game, as the new profile fields `large` and `turn`.
  - **d86a26f1** and **870f45bd** fix what the tests and pictures showed: the corner of the small screen in turned pictures, the outermost line of pixels, the names of the rows, the preview of the stick, and the speed display beside the menu. Reset and Stop are right below the running game now.
  - One older fault showed up: "Average fingers" only counted after the screens had been set up again.
  - `tools/menu/one_panel_test.py` is new, 94 checks in fifteen parts. All older tests pass, and the usual views are identical to the library build, pixel by pixel. See the [test report](TESTS.md#milestone-6-part-4--one-panel).
  - `tools/widescreen/scene_test.py` sets the arrangement of the screens itself now. Five of its checks failed when another test had left a gap between them.
  - `tools/start_simulator.py` is new. The simulator froze or ended with code 5 while RivaTuner Statistics Server was open on the PC, because such overlay programs put a DLL into it. The script starts it without that, and the other program can stay open.
  - The debug APK for all three processor types is built from 870f45bd with the unchanged signing key and installs over the library build. The local package is `../Milestone-6-part-4/`. The owner approved it, and it was published on 2026-12-28 as [twinleaf-m6-part-4-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-4-debug), tagged at 86e18fd3. The public files are byte-identical to the tested ones.
- On 2026-12-28 the owner tried part 4 on their Thor: "trying to swap back to both panels after selecting one crashes the game, when touching the small screen on one large, it focuses the big screen and moves my character, i dont know if this is intended. if it is keep it as it is but fix the crash please". The touch is intended, because the top screen of a DS cannot feel one, and it stays as it is.
- **The fix is done and tested in the simulator, which never showed the crash itself.** Two faults at exactly this place are proven there, and the published build has both. See the [test report](TESTS.md#milestone-6-part-4-update-1--from-one-panel-back-to-both).
  - **2bab14ea** has the fix. The thread that draws now leaves the window of a panel before Android takes it away (`EmulatorSurfaceView.kt`, `FrameRenderCoordinator.kt`, `GlContext.kt`). It keeps its OpenGL context on a tiny surface of its own while there is no window. Nobody waits for this thread for more than a second, and the lists it uses need no lock. An error while drawing on a panel no longer ends the app. The app tries that panel again.
  - **System → Last crash** is new, also in 2bab14ea. `impl/system/CrashReport.kt` reads what Android 11 and later note about the end of an app, and shows the reason and the place in the code. The text can be shared from there. The app sends nothing by itself. After the update it also shows a crash of the build before, for an exception only until the device is restarted.
  - **f560f808** adds **System → Last problem**. An error with a panel does not end the app any more, so without this row nobody would learn about it. It says what went wrong and where in the code.
  - The pad stays on its row when a choice adds or removes rows above it.
  - **65889ddf** corrects the note about Wide 3D in the Display tab. After a change of the panels it was read a moment too early.
  - `tools/menu/one_panel_test.py` has two new parts, `switch` and `stuck`, `tools/menu/menu_test.py` has the new part `crash`, and `EmulatorSurfaceViewTest` and `CrashReportTest` are new. All older tests pass as before, and the usual views are identical to part 4, pixel by pixel. Five checks of the older tests could fail for reasons of their own: after an app had hung, when the clock changed during a comparison, and when Home was pressed before the game had begun. They are corrected.
  - The debug APK for all three processor types is built from f560f808 with the unchanged signing key and installs over part 4. SHA-256 `1820351089f4eef300f142d05f3646af7f5843738c4e8526fe87a89b8e923430`. The local package is `../Milestone-6-part-4-update-1/`. The owner approved it, and it was published on 2026-12-29 as [twinleaf-m6-part-4-update-1-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-4-update-1-debug), tagged at 490e3f77. The public files are byte-identical to the tested ones.
- On 2026-12-29 the owner tried update 1 on their Thor: "this was the last crash, its good now though". They also sent what **Last crash** says about the end of part 4. With it the cause is clear, and the crash can be repeated in the simulator. See the [test report](TESTS.md#the-cause).
  - The app hung. The thread that draws was waiting for the next picture of a paused game, with a time limit from Android that practically never came. To add the second panel, the main thread waited for a lock that this thread held, and after five seconds Android ended the app. Since 2bab14ea the main thread needs no lock there.
  - `tools/menu/one_panel_test.py` has the new part `endless`, in which a debugger sets such a limit. Part 4 fails it, and update 1 passes.
  - **Found on the way:** the wait itself is still possible in update 1. Until the game goes on, the picture behind the menu then stands still, and going from both panels to one takes two seconds. With **Continue where you left off** switched off, **Stop** crashes the app in that moment. With the normal setting it does not.
- Asked on 2026-12-29 whether the wait itself should be fixed too, the owner answered "Fix it".
- **Update 2: done and tested in the simulator.** See the [test report](TESTS.md#milestone-6-part-4-update-2--the-wait-behind-the-crash).
  - **e99ae6bc** limits the wait. Whatever Android says, the thread that draws waits for two pictures of a DS at most, about 0.03 seconds (`limitWait` in `FrameRenderCoordinator.kt`). A lock in `MelonDSAndroidJNI.cpp` keeps the emulator until the picture that is being drawn is on the panels.
  - **5d0aad85** gives Stop its turn after one picture. The thread that draws asks for one picture after the other, so it could otherwise take the lock again before Stop wakes up. This was never seen here, so it is a precaution.
  - `LimitWaitTest` is new, and the part `endless` of `tools/menu/one_panel_test.py` has six checks instead of two. Update 1 fails four of them. All older tests pass as before.
  - The debug APK for all three processor types is built from 5d0aad85 with the unchanged signing key and installs over update 1. SHA-256 `f4c6b73d6f2cfe1865130bb812b5e9f92c1533663305938acd05382ced74e6f7`. The local package is `../Milestone-6-part-4-update-2/`. The owner approved it for a release: "publish it once the tests pass". It was published on 2026-12-29 as [twinleaf-m6-part-4-update-2-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-4-update-2-debug), tagged at 4f9f8dbc. The public files are byte-identical to the tested ones.
- On 2026-12-29 the owner tried update 2 on their Thor with a [list of five checks](TESTS.md#thor-verification-12): "They all passed". They supplied no measurements. Milestone 6 is complete and confirmed.
- **Next:** Milestone 7, sharper textures and light. The owner gave the go-ahead the same day: "Milestone 7".

## Milestone 7 · 2026-12-29

- **Plan:** [MILESTONE-7.md](MILESTONE-7.md). Four parts, each with its own switch: sharper textures, soft shadows in corners, rim light, sun shadows.
- **Method:** tried out on the PC before any app code was written, with own drawings and with textures from saved places in the owner's two games. Those stay on this PC. It follows the direction of the borders and keeps every color between those around it. The attempts before it lost thin lines or drew bright rims.
- **Test scene:** [Prism Studio](../tools/panel-test/README.md#prism-studio), a room with eleven views of what filters for textures often get wrong.
- **Filter:** `renderer/TextureFilter.cpp` makes the new pictures beside the game, on one to three threads. `tools/textures/test_textures.py` checks it without a game: all seven texture formats against the decoder of the core, seams to the bit, letters, dots, lines, gradients, borders, hidden colors and the threads. 2519 of 2519 checks pass in the simulator. Of 28 copies with a fault put in on purpose, 25 are caught. Two others draw the very same pictures, and one needs a rare mix of holes and patterns.
- **Into the 3D picture:** a texture without an image from an HD pack goes to the filter, and the shaders of the packs draw the new one. Films and flat pictures in their own size keep their squares.
- **Switch:** **Graphics → Textures** with Original, Smooth and Sharp, for each game (`textures` in its profile). It shows at once behind the menu, and the library has it too.
- **Ends of pictures:** `renderer/SurfaceBorders.cpp` compares all surfaces of a frame. Where one ends together with its picture, it only shows colors of its own part of the texture. Where another one goes on, the picture goes on. The owner's two games showed why that takes more than one rule. Ground pieces that meet do not always fit exactly, most surfaces are cut into triangles, and many parts of figures take their color from one single spot, often right beside a transparent one. Before that rule, an owl in Animal Crossing had no shoulders.
- **Tests:** All 41 checks of `tools/textures/scene_test.py` pass with Prism Studio in the simulator, and 2649 of 2649 of the native test, which now covers the ends of pictures too. `tools/check_shaders.py` compiles all 42 shaders that are new or changed for OpenGL ES 3.2, which the Thor has and the simulator does not.
- **The owner's games:** Phantom Hourglass and Animal Crossing ran in 12 saved places with every choice, without a crash. The pictures were compared by eye.
- **Speed in the simulator:** 60 pictures a second with every choice, at the same processor time. New textures of a place take 0.02 to 0.43 s of work once, beside the game. The simulator draws with the graphics chip of the PC, so this says nothing about the Thor.
- **Older tests:** all of them passed on the same code, and with Textures on Original 29 of 30 views are identical to the release before it. The last one only differs in a dot that always moves. The numbers are in the [test report](TESTS.md#milestone-7-part-1--sharper-textures).
- **Build:** 6ff7fe07 for all processor types, SHA-256 `ccfda8c731d8f4f015a36162dd2ba0f10c916debfe3ef1bebfb136924fd47c59`. It was never released, because the build with the light below has everything of it.
- **Soft shadows, rim light and sun shadows:** done and tested in the simulator. **Graphics** has a row for each of them with Off, Soft and Strong (`shadows`, `rim` and `sun` in the profile of a game). [MILESTONE-7.md](MILESTONE-7.md#light) says how they work.
  - **48da4eea** and **067f056f** add the first two. `renderer/SceneLight.cpp` draws the light after the opaque surfaces and before the see-through ones. `ViewDepth.cpp` turns the depth of a frame into distance. What a game draws flat comes after the light, so numbers and letters stay as they are.
  - **3047ee86** and **7889f2cc** add the sun. `SunView.cpp` finds the ground in each frame, keeps the sun in its place while the camera turns, and collects every surface that throws a shadow. `app/CMakeLists.txt` adds three calls to the copy of the core's `GPU3D.cpp` for that. The core itself did not change.
  - **b7799803** corrects what the own scenes showed: shadows on a painted sky, a bright line at the horizon, a closed room in the dark, stripes, and bright lines on floors that end in the dark. `ViewSamples.cpp` looks at the visible surface in 192 places for that.
  - **143de37c** gives each screen its own sun, for games that draw a 3D world for both by turns.
  - **bf18bdf5** makes sure that a graphics chip reads the packed shadows with full precision.
  - **76d7065b** keeps the reason if a graphics chip refuses one of the new shaders. The game goes on without that part, and **System → Last problem** has the reason. Only a Thor can tell whether that ever happens there.
  - `tools/light/test_light.py` and `tools/light/picture_test.py` are new, and Prism Studio has a twelfth view, a floor that ends in the dark. The results are in the [test report](TESTS.md#milestone-7-parts-2-to-4--light).
  - The app needs 0.1 to 0.4 ms per picture on the processor of the PC to find the sun and collect the shadows. What the light costs on the graphics chip of the Thor is not known.
- **Found on the way:** every build so far has its native code compiled without optimization, because Android's tools do that for debug builds. A test build with `-DCMAKE_BUILD_TYPE=RelWithDebInfo` needed 24 to 38 percent less processor time. That is not part of this milestone, and the owner has not decided about it.
- **Build of the whole milestone:** 76d7065b for all processor types, SHA-256 `292b41a55f0cc951c01f87597c0142778063c00e268fe92fc0965e8ece82c2b7`. The local package is `../Milestone-7/`. The owner approved it for a release: "Publish it and tell me what to test". It was published on 2026-12-29 as [twinleaf-m7-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m7-debug), tagged at 86a3ccbe. The public files are byte-identical to the tested ones.
- The owner tried it on their Thor with a [list of six checks](TESTS.md#thor-verification-14): "They all passed". They supplied no measurements. Milestone 7 is complete and confirmed.
- The owner chose what comes next the same day: "okay faster build". The section below is about it.

## Milestone 7, update 1 · 2026-12-29

- **A new rule of the owner:** "from now, i'd like you to ask me questions before starting stuff, like ask me 5 questions on your ideas of waht you're going to be coding". So every new piece of work begins with five questions about what is planned, and the code comes after the answers.
- **What it is about:** the emulator inside the app, compiled like a finished app. The five questions and the owner's answers are in the [plan](MILESTONE-7.md#update-1--a-faster-emulator). The goal is a cooler Thor and a longer battery, with all settings as they are.
- **95afc406** gives the native code of the debug app the build type `RelWithDebInfo` (`app/build.gradle.kts`). The Kotlin side stays a debug build. Seven switches of the emulation thread are atomic now.
- The same commit adds a second line to **Graphics → Speed**: processor time per picture, power and temperature of the battery, from the last minute of normal play (`ui/emulator/render/PlayCost.kt`, `getPlayed` in the JNI).
- **17b1ae81** corrects one function in this project's copy of the OpenGL renderer. It turned two pixels at once in memory that is only aligned for one. The core does the same, and ARM64 allows it. Two strict builds for the simulator looked for such places, and this was the only one.
- **Speed in the simulator:** At normal speed, the app needs 24 to 34 percent less processor time, measured in six places of Prism Studio and of the owner's two games. With fast forward on Max, it makes 1.5 to 2.1 times as many pictures. None of this predicts the Thor.
- **Tests:** All 86 JVM tests, all 21 instrumentation tests and every older test in the simulator passed, on exactly this file. One check of tools/menu/one_panel_test.py had a fault of its own and is corrected. The pictures are the same as in the released Milestone 7. The numbers are in the [test report](TESTS.md#milestone-7-update-1--a-faster-emulator).
- **First tests on the Thor's processor:** the owner connected it with USB debugging. Four test programs passed there, without the app and without installing anything: widescreen, states, light and textures. One of them painted its test picture differently on this processor and is corrected (`tools/textures/texture_test.cpp`).
- **Build:** 17b1ae81 for all processor types, SHA-256 `d6773d220e0aadd6717892c61002d63f174356cdc4f78b25bff2a27035a5a05d`. It is 6 MB smaller than the one before. The local package is `../Milestone-7-update-1/`. The owner asked for its release the same day: "publish it once the tests pass". It was published on 2026-12-29 as [twinleaf-m7-update-1-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m7-update-1-debug), tagged at d537f009. Both files were read back from the public links, and their hashes match. The 17 older releases are unchanged.
- **A test app for the owner's Thor:** "Twinleaf Test" (`-PtestApp`, manifest in `app/src/testApp`) and `tools/device/speed_test.py`, which compares builds there. The owner answered five questions about it first, and [DEVICE-TESTS.md](DEVICE-TESTS.md) has their answers and the rules. Both work in the simulator. The normal app did not change.
- **Measured on the Thor,** with the test app, after the owner had said that it was free: the processor has 28 to 37 percent less to do, the whole device uses 22 to 33 percent less power in the two games, and fast forward is 2.7 to 3.6 times as fast. After 8 minutes in Phantom Hourglass with everything on, the processor is at 50 °C instead of 64 °C. The numbers are in the [test report](TESTS.md#on-the-thor-in-the-test-app).
- The Thor tells what comes in through USB and what goes into its battery, so power can be compared over the cable. The script reads that now, with the temperatures and the load of the graphics chip.
- The published build was then installed in the owner's own app over the cable, as a normal update, and not started there.
- **The owner's report from normal play:** 11.6 ms processor time per picture, 2.5 W and battery 27 °C over the last 60 seconds. That fits what the test app showed with this build, 10 to 12 ms, and the old way needed 14 to 17 ms. The rest of the [list of checks](TESTS.md#thor-verification-15) is open, for example how long the battery lasts.

## Milestone 8 · Part 1, smooth letters

- **Go-ahead:** on 2026-12-29 the owner asked for the five questions and answered them. The answers are in the [plan](MILESTONE-8.md#the-owners-answers). The letters come first, the textures tab follows as its own release.
- **What was looked at first:** the fonts in the owner's two games, on the PC only. Phantom Hourglass has five in Nintendo's common format, thin ones with one bit per pixel and soft ones with up to seven shades. Animal Crossing has five in a format of its own, with one bit per pixel.
- **Reading:** `renderer/GameFonts` goes through the file of the game after the start, a few milliseconds in each picture. It reads Nintendo's font format, also packed and in archives, and the three files that Animal Crossing has for each font. It trusts no number in the file.
- **Understanding:** `renderer/GameLetters` finds out which color of a font is ink, soft edge or shadow, and joins fonts that a game has twice. It leaves out what is not clear.
- **A new look:** the owner tried nothing yet, but saw pictures of the letters on 2026-12-30 and did not like many of them. They got pictures of all letters and of three ways to draw them, and chose the letters of the device's typeface with round ends. `LetterOutlines.kt` gets the outline of a character from Android, and `renderer/TypefacePen` puts it in the place of the game's letter with a pen as thick as the strokes of the game. `GameFonts` reads which character a letter is, and `GameLetters` refuses fonts and signs that do not look like the typeface.
- **Drawing from the pixels**, for everything that the typeface does not have: `renderer/LetterPen` draws thin letters as a round pen would. `renderer/SoftPen` finds the strokes of a letter with soft edges, by moving them until one pen leaves the same shades. That runs beside the game.
- **Finding:** `renderer/GlyphFinder` was made for HD packs. It also knows soft edges now, compares eight letters at once, and only searches the lines around a change. `renderer/ScreenLetters` draws the letters of a pack and of the game together, and `PackCompositor` no longer has any of it.
- **The choice:** **Graphics → Letters**, Original or Smooth, for every game (`Field.letters`). The row says so if the app cannot read the letters of a game. The library knows it after the game has run once (`game_facts`).
- **[Prism Letters](../tools/panel-test/README.md#prism-letters)** is a new scene with three fonts of its own, packed as games do it.
- **Tests:** two new ones, `tools/letters/test_letters.py` and `tools/letters/scene_test.py`. They found two faults before anybody saw them. While the choice is Original, every still picture is the same as in the published build. Every older test passed on the final file. Five of the owner's games were checked on their Thor, in the separate test app. The numbers are in the [test report](TESTS.md#milestone-8-part-1--smooth-letters).
- **Build:** 004053c1 for all processor types, SHA-256 `c7054fbaa9cea4222a0a5d2b3ffe7fa813b1adb2aee02e63e953fe468d96f312`. The local package is `../Milestone-8-part-1/`. The owner had said "publish or test, whatever you think takes priority go for it", and about the new letters "look b looks good enough for now". It was published on 2026-12-30 as [twinleaf-m8-part-1-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-1-debug), tagged at 1a4a035d. Both files were read back from the public links, and their hashes match. The 18 older releases are unchanged.
- **Next:** the textures tab, which the owner's answers cover too. They also think about changing the look of the menus a little, after the video that shows what they want. That needs the five questions first.

## Milestone 8 · Part 1, update 1, thinner letters

- **Why:** on 2026-12-30 the owner looked at the old and the new letters side by side and asked for "a bit less bolder" ones, first only as a test. They got a picture of three versions and then wrote "Publish so I can test".
- **What changed:** the size of the pen in `renderer/TypefacePen`, one line of code. The strokes are 18 percent thinner. Eleven of thirteen measured fonts have 0.94 to 1.01 times the ink of the game now, instead of 1.08 to 1.19 times. Two fonts that are bold in the game look thinner than there.
- **Tests:** `tools/letters/scene_test.py` checks the thickness by itself and recognizes letters of the typeface by how far their ink moved. Every older test passed on the final file. The numbers are in the [test report](TESTS.md#milestone-8-part-1-update-1--thinner-letters).
- **Build:** e86ddd37 for all processor types, SHA-256 `d53c25d804aedfacb507ac45fc2c7a9ec9fd6b9d303d3d3c1882b32055d41d5f`. The local package is `../Milestone-8-part-1-update-1/`. It was published on 2026-12-30 as [twinleaf-m8-part-1-update-1-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-1-update-1-debug), tagged at 698b3817. Both files were read back from the public links, and their hashes match. The 19 older releases are unchanged.
- **Next:** as before, the textures tab or the look of the menus, whatever the owner wants first.

## Milestone 8 · Part 2, the Textures tab

- **Go-ahead:** the owner's answers of 2026-12-29 cover it, and on 2026-12-31 they wrote: "Do step 2, then stop: Textures tab: all 3D textures a game has shown, with export as an HD pack".
- **The list:** `renderer/SeenTextures` holds every texture that the 3D scene has used since the start of the game, with its colors. `TextureReplacer` looks through the scene every third picture and adds what is new. It does so for every game, also while no pack and no filter is on. Films only add a few pictures.
- **The tab:** `ui/emulator/TexturePage.kt`, after Packs in the menu of a running game. It has small pictures of all textures, those on the screens first, and a larger look at one beside its version four times as large.
- **The file:** `packs/PackExport.kt` writes a zip that works as an HD pack at once: `textures`, `originals`, `pack.json` and a short explanation. It goes on when the menu closes. **Cancel** removes the unfinished file. A file never gets larger than what the app can import.
- **Found by the tests and fixed:** Android damaged the end of the zip when the compression changed in the middle. Some textures got a name that no pack can match. Cancel left the tab at "Writing". Watching cost two percent of the processor time at first, and now the difference is too small to measure. An older fault is gone too: the menu of a game stayed open when the home screen started another one.
- **Tests:** `tools/textures/list_test.py` is new, `texture_test.cpp` has more than 2000 new checks, and ten new tests cover the file. The owner's five games ran in the simulator, and the app could import all five files again. The games then look as if the filter draws their textures. Every older test passed on the final file. The numbers are in the [test report](TESTS.md#milestone-8-part-2--textures-tab).
- **Build:** 73a38050 for all processor types, SHA-256 `8e996340b29b9fd4d3864e39bda86fd627665bc8912f1c9a25d0646d309ab767`. The local package is `../Milestone-8-part-2/`. It was published on 2026-12-31 as [twinleaf-m8-part-2-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-2-debug), tagged at b2ed89e1. Both files were read back from the public links, and their hashes match. The 20 older releases are unchanged.
- **Next:** the owner's report from the Thor. On 2027-01-01 they asked for ten questions about the look of the menus, and their answers are the plan of [Milestone 12](MILESTONE-12.md). Part 1, the new look and the library like a 3DS, is next.

## Milestone 12 · Part 1, a new look and the library like a 3DS

- **Go-ahead:** on 2026-12-30 the owner thought of redesigning the menus a little, and on 2027-01-01 they asked for ten questions about it. They chose from sketches of both looks, of two libraries and of two kinds of letters. The answers are in the [plan](MILESTONE-12.md#the-owners-answers).
- **The looks:** `profiles/TwinUi.kt` has all colors, letters and shapes of both, and `profiles/GameColor.kt` finds the color of a game and keeps every text easy to read on it. `ui/menu/Backdrop.kt` is what lies behind a page: the color of the game, or a blurred picture of it. Every row of a tab is a card of its own now. The letters are Nunito (open license), and the file is in the app.
- **The library:** `ui/romlist/Shelf.kt` has the tiles and the buttons around them, `Hero.kt` the chosen game on the upper panel, and `LibraryPanels.kt` decides which panel shows what and what each key does. The bar at the top with its menus is gone. What was in there is on the page for all games.
- **The last scene:** `ui/emulator/render/SceneCamera.kt` copies the picture of one screen when a game is left, as sharp as it was drawn, and `impl/SceneStore.kt` keeps one per game on the device. The library shows it on the tile and over the whole upper panel.
- **Found by the tests and fixed:** the pad was on a button after a start with an empty library, the names of the buttons above the games never appeared, the library came back scrolled to another place, a long library stayed at its end after a new order, and a tap on a game while the search was open left the question on the upper panel.
- **An older fault, fixed:** with the menu open, the picture behind it could keep its coarse textures or letters until the game went on. The app now draws two more frames once everything is ready, and it waits for letters too (`EmulatorViewModel.finishWhilePaused`, `SmoothLetters::Unfinished`). That was so since Milestone 7.
- **Tests:** `LookTest.kt` is new, and `tools/menu/library_test.py` was rewritten. Every older test passed on the final file. The numbers are in the [test report](TESTS.md#milestone-12-part-1--a-new-look-and-the-library-like-a-3ds).
- **Build:** 15044b89 for all processor types, SHA-256 `42953a663de5b2c6ca84a60e75e4e90c8bf78558dec633a153a3607c703d6a1a`. The local package is `../Milestone-12-part-1/`. It was published on 2027-01-02 as [twinleaf-m12-part-1-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-1-debug), tagged at ebaa6f8c. Both files were read back from the public links, and their hashes match. The 21 older releases are unchanged.
- **Next:** the owner's report. Then part 2, the quick page and the save states with big pictures and names. Their answers cover it.

## Milestone 12 · Part 2, the quick page and states with names

- **Go-ahead:** the ten answers of 2027-01-01 cover it, and on 2027-01-02 the owner asked for it.
- **The quick page:** the first tab of a running game begins with Resume, Quick save and Quick load (`EmulatorMenu.quick`). `ui/menu/Pins.kt` knows which settings are pinned, and `PageBuilder.pinned` lets the page of another tab build only these rows. So a pinned setting is the same one as over there. **X** or a finger that stays on a setting pins it (`TabbedMenu.tellPin`).
- **States:** `ui/menu/BigCards.kt` has the cards with a picture over their whole width. The name is in `SaveStateSlot.name`, and `FileSystemSaveStatesRepository` keeps it on the device. A state has a second, sharp picture beside its small one (`SaveStateScreenshotProvider.getSceneFile`, `SceneStore.load`), made like the last scene of a game. The files of the states did not change.
- **The pad goes along** with a state that moves to another place (`Stop.name`, `MenuCursor.follow`).
- **Found on the way and fixed:** a quick press could have saved over the state that somebody wanted to load. A state could keep the picture of the one before it when the menu closed at once, and that is older than this part. The library would have taken the wrong screen for the circle of the stylus.
- **Tests:** new parts `pins` in `menu_test.py` and `named` in `library_test.py`, and `AgeTest.kt`. Every older test passed on the final file. The numbers are in the [test report](TESTS.md#milestone-12-part-2--the-quick-page-and-states-with-pictures-and-names).
- **Build:** 5b4292d5 for all processor types, SHA-256 `896689c904f43308330faa05a4860d1cb39578e453fdba0ad1e38f0b06b4d859`. The local package is `../Milestone-12-part-2/`. It was published on 2027-01-02, after the owner's yes, as [twinleaf-m12-part-2-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-2-debug), tagged at a7f3586c. Both files were read back from the public links, and their hashes match. The 22 older releases are unchanged.
- **Next:** the owner's report on parts 1 and 2. Then part 3: loading screen, movement and soft sounds. Their answers cover it.

## Milestone 12 · Update 1 of part 2, a clearer glass and no frozen panel after sleep

- **Why:** on 2027-01-02 the owner asked why the dark look is not as see-through as the sketch that they had chosen. They were right. `Glass` shrank the picture of the game to 48 x 36 pixels before it blurred it. On a page of the Thor that is a blur of about 32 dp, and the sketch has 6 dp. One bright place also made the whole picture darker. I had tested that the text is readable, but never put the app beside the sketch.
- **Glass** (`ui/menu/Backdrop.kt`) now has 180 lines and the blur of the sketch. All of it gets so dark that most places are dark enough for light text, and only the brightest ones lose more. A thin shade lies over the part below the tabs, because the cards add light there. The small gray text of the dark look is a little lighter.
- **Work:** the glass is made away from the main thread. A menu opens at once with the color of the game, and the glass fades in. The library keeps the glass of each game.
- **Found on the way, a real fault of parts 1 and 2:** after sleep, the library could freeze on the upper panel and take no keys any more. When the device wakes up, Android can report the second panel a moment later than the first one. The library then puts its tiles on the upper panel and moves them down right after that. A listener in `Shelf.reveal` holds back the next picture of a window until the tiles are in their place. When the tiles had moved on, it did not find itself any more to go, and it held back every picture of the upper window for good. After five seconds without an answer to a key, Android says that the app does not respond. Milestone 8 did not have this.
- **The fix:** the listener goes when the tiles leave their window.
- **How it was found:** one check of `library_test.py` failed after sleep, and passed the next time. It failed in the published build as well. A recording of the drawing steps (`atrace`) showed that the upper window got its surface, and that its drawing was cancelled 95 times in a row.
- **Tests:** a new part `waking` in `library_test.py`, which the published code fails. Two new ones in `LookTest.kt`, and `GlassTest.kt` for the part that only Android can do. The numbers and the comparison with the sketch are in the [test report](TESTS.md#milestone-12-part-2-update-1--a-clearer-glass).
- **Build:** 60da74a5 for all processor types, SHA-256 `d05b6d8265c4ccfc5f4f28500ae7f11e4f0426a97937cea67c6988e32a145ff9`. The local package is `../Milestone-12-part-2-update-1/`. It was published on 2027-01-02, after the owner's yes, as [twinleaf-m12-part-2-update-1-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-2-update-1-debug), tagged at 2dd994d7. Both files were read back from the public page and are byte-identical to the tested ones.
- **Next:** the owner's report on both parts and this update.

## Milestone 8 · Part 3, Remastered and Re-Game

- **Go-ahead:** on 2027-01-02 the owner sent two pictures with a typeface that they like, and asked for a showcase of all letters in that style. They liked it and wrote: "Yes it's good, can you add it to the emulator, but as a third option in the letters setting, call it remastered." Five answers came before the work, and one of them added a fourth choice, **Re-Game**. They are in the [plan](MILESTONE-8.md#remastered-and-re-game).
- **The alphabet:** `tools/letters/alphabet.py` draws 123 signs from curves and writes their outlines into `renderer/Alphabet.inc`. 29 letters of the showcase were traced from the owner's pictures, where they come from somebody else's font. None of them is here. Each letter was drawn anew.
- **In the place of a game's letter:** `renderer/Alphabet` learns from a font of the game on which line its letters stand, how high they are and how wide it runs. All letters of the font then get one size. `TypefacePen` can also take ink away along an outline now, which makes strokes thinner.
- **The choice:** `Field.letters` has the numbers 2 and 3 for Remastered and Re-Game. Original and Smooth are the same as before, and a change counts at once behind the menu.
- **Changed after looking at the owner's games:** digits nearly touched each other, so letters are at most half a pixel of the DS wider than those of the game. In Re-Game, k and w looked bolder than n and e, the tilde and the ring of Å nearly vanished, and the dot of i lay on its stem in Animal Crossing. All of this is fixed, and the tests measure it.
- **Tests:** a new part `alphabet` in `test_letters.py` and a new part `looks` in `scene_test.py`. The numbers are in the [test report](TESTS.md#milestone-8-part-3--remastered-and-re-game).
- **Build:** [a09296ab](https://github.com/aquabender/dsEmuRemastered/commit/a09296ab) for all processor types, SHA-256 `bdbaba0e8f83af943a95fd7973d55779af69804d4df360f73d0901f256d2ee61`. The local package is `../Milestone-8-part-3/`. It was published on 2027-01-02 as [twinleaf-m8-part-3-debug](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-3-debug), tagged at 1b9abacf, after the owner wrote: "Just publish for now. Nothing else". Both files were read back from the public page and are byte-identical to the tested ones.
- **Next:** the owner's report. Then, when they say so, part 3 of [Milestone 12](MILESTONE-12.md): loading screen, movement and soft sounds.
