# Twinleaf DS test report

## Scope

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

## Pending hardware

No authorized AYN Thor was attached. Do not sign off on hardware or audio from simulator results.

1. Record Thor model, OS, display modes and firmware. Install the two builds side by side and use copies of the same test program in separate folders. Use the same graphics settings. Confirm launch from both panels, identify symbols, reset to Auto and reconnect with HDMI and recording active. Ensure no gameplay appears on a third display.
2. Use the nine targets. Draw a diagonal while holding Right. Drag outside each boundary. Swap mid-stroke, lift, swap back and look for stray lines. Repeat ten times and repeat across sleep, wake, losing focus, panel off/on, background and resume.
3. Verify all 12 indicators by position. Remap controls and test pause, fast-forward, D-pad library navigation and A confirmation. Confirm no virtual buttons or unintended game inputs during pause.
4. Save a drawing to an empty state slot, clear with B, reload and compare. With user-provided save-capable software, save normally, exit via pause, reopen and check progress. Back up before any import. Verify other apps' files remain unchanged.
5. For both builds run ten minutes each at 60 and 120 Hz where supported. Record emulator speed and audio glitches using suitable audio-capable software. Sample `adb shell dumpsys meminfo PACKAGE` at start and end. Use SurfaceFlinger frame timelines per surface for presentation intervals. Inspect both physical panels for tearing, stalls and latency. Report submitted frames separately from measured presentation. No timings or memory claims are inferred here.
