# Twinleaf panel test

Set ANDROID_HOME to the SDK containing NDK 28.0.13004108. From the repo root run
`python tools/panel-test/build.py` with Python 3.10 or newer and copy
`tools/panel-test/Twinleaf.nds` to your local games folder. Use direct boot.
The homebrew header intentionally contains no vendor logo. This program targets
melonDS native DS mode and its raw SPI coordinates. No external BIOS is needed.

The blue upper LCD has a moving white tick and a yellow D-pad cursor. Indicators
across the top correspond to A, B, Select, Start, Right, Left, Up, Down, R, L,
X and Y. Drag over the nine lower targets to draw white lines. B clears the grid.
Check that pen-up moves between targets do not draw lines. Save a state with a
distinct drawing, clear and reload. This program has no battery save or audio.

## Prism Ridge

With the same NDK run `python tools/panel-test/build.py --prism`. Put the separate Prism.nds in your DS library. The original Twinleaf.nds and its profile remain unchanged.

This original direct-boot test uses the DS geometry engine for a faceted crystal, circular sun and landscape. The second LCD contains a native bitmap font and three resolving patterns. DS X toggles rotation. The D-pad moves the model and DS A resets the reference frame. The lower button indicator lights while a button is held. Default Android mappings use the north face button for DS X and east for DS A.

Start in Classic. Capture a screenshot after releasing A. Compare identical framing, sun shape, facet edges, stripes and the smallest lettering after each change. For motion tests, start rotation with X, allow a warmup and sample both SurfaceFlinger layers with `python tools/panel-test/pace.py SERIAL --seconds 20`. Use 600 seconds for a sustained run. Automatic layer discovery targets the API 33 AVD. Check `adb -s SERIAL shell dumpsys SurfaceFlinger --list` for the host and peer SurfaceView layers and pass both exact names with `--layers HOST PEER` if needed. The sampler retries brief ADB disconnects and stops if successive layer histories do not overlap. Restart it if a surface changes, you swap apps or ADB remains unavailable. Some devices withhold actual presentation timestamps. Do not equate frame submission with presentation or simulated input with physical latency.

## Prism Horizon

Run `python tools/panel-test/build.py --wide` with the same NDK. Copy **Horizon.nds** to the DS folder and [horizon.json](../../docs/profiles/horizon.json) to Downloads. Use the **Prism Horizon** library entry. Each test target has a separate identity. The default and `--prism` outputs are unchanged.

The new target shares the ARM7 pen reader, ARM9 drawing functions and scene geometry with Prism Ridge. Booting on an older emulator gives a 4:3 reference. On a supported Twinleaf build use [the widescreen test sequence](../../README.md#milestone-3-part-2--widescreen). The left beacon is gold and the right beacon is teal. Both are submitted in either mode and clipped naturally by the DS geometry engine. The touch chart represents the visible frustum. Move the crystal to either edge to check the motion limits. Start pauses and Select runs a short scripted view. This fixture has no audio or battery save.

Any source or toolchain change that changes the ROM digest requires re-verifying the handshake, updating HorizonCamera.kt and the sample profile together, then rebuilding the APK. Never substitute a filename or header-only check.
