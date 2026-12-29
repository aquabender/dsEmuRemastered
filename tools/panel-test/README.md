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

## Prism Gallery

Run `python tools/panel-test/build.py --gallery` with the same NDK. Copy **Gallery.nds** to the DS folder. This scene exists to test HD packs. The other three ROMs are unchanged by it.

The upper LCD is a textured room. Its art covers all seven DS texture formats:

| Object | Format | What it checks |
| --- | --- | --- |
| Brick walls | 16 colors | Repeating texture, large area |
| Floor and ceiling | 256 colors | Mirrored repeat, two sizes of tile |
| Crate | 16 colors | Rotation, shading, a pack entry that accepts any palette |
| Banner | 4 colors | One texture with three palettes. The pack covers teal and crimson. Gold must stay original |
| Fern | 16 colors, color 0 clear | Cutout edges |
| Glass | A3I5 | Translucency with opaque lead |
| Lamp glow | A5I3 | Smooth alpha |
| Tapestry | 4x4 compressed | Block format with clear texels in the fringe |
| Painting | Direct color | No palette at all |
| ORIGINAL plaque | 4 colors | Never in the pack, so it must always show DS art |

The lower LCD has proportional, word-wrapped text on a dithered gradient, a line whose ink changes with the banner and a line with `&`, which the font pack leaves out on purpose.

| Input | Effect |
| --- | --- |
| Spin or DS X | Turns the crate |
| Palette or DS Y | Cycles the banner palette and the ink color |
| Move or Select | Rewrites every texture and palette at another VRAM address. The picture must not change |
| Reset or DS A | Returns to the exact starting frame |
| D-pad, L, R | Moves the camera |

The art is original and drawn by `gallery_art.py`, which needs NumPy and Pillow. `gallery.bin` holds its DS versions so the ROM builds without them. `python tools/panel-test/gallery_art.py --pack tools/panel-test/Gallery.nds OUTPUT.zip` builds the matching HD pack for that exact ROM. [gallery.json](../../docs/profiles/gallery.json) is a profile that uses it.


## Prism Road

Run `python tools/panel-test/build.py --road` with the same NDK. Copy **Road.nds** to the DS folder. This scene tests widescreen for commercial games. The other four ROMs are unchanged by it.

Unlike Prism Horizon, it knows nothing about the emulator and never asks for a wider view. It works like many commercial games. Its 4:3 ratio is the number `1555`, stored in the middle of the program for the camera and again in the data for the test that skips objects outside the view. The build script finds both addresses in the linker map and prints the line for [widescreen.txt](../../app/src/main/assets/widescreen.txt).

| What to look at | 4:3 | 16:10 | 16:9 |
| --- | --- | --- | --- |
| VIEW RATIO on the lower LCD, as the game reads it | 1.333 | 1.600 | 1.778 |
| Gold and teal posts | Hidden | Visible | Visible |
| Red and blue posts | Hidden | Hidden | Visible |
| Sun | Round | Round | Round |
| Gold frame at the top right, a flat 2D square | Square | Stretched | Stretched |

| Input | Effect |
| --- | --- |
| DS X | Drives |
| DS Start | Opens and closes a flat menu. Its circle and square must keep their shape |
| DS Select | Plays a film scene for 180 frames. It has its own ratio of 2.400 and black bars |
| DS A | Returns to the starting frame |
| Touch | Draws on the lower LCD |

A change to the scene or the toolchain can move the numbers or change the header checksum. Then copy the printed line to `OWN` in [convert.py](../widescreen/convert.py) and run it again.

## Prism Isle

Run `python tools/panel-test/build.py --isle` with the same NDK. Copy **Isle.nds** to the DS folder. This scene tests widescreen without a patch. The other five ROMs are unchanged by it.

The 3D world is on the touch LCD and is played with the pen, like in many adventure games. The program knows nothing about the emulator, and no number in it makes its view wider. The upper LCD names the current view and effect.

| Input | Effect |
| --- | --- |
| Pen | Picks a gem and shows the position that the game reads. Gems 8 and 9 lie outside of a 4:3 view, so the pen cannot reach them |
| D-pad, L, R | Moves the camera sideways |
| DS X | Next view: island, shore, a 2D sky behind 3D trees, backpack, a sky painted as one 3D picture, a dark room |
| DS B | Next effect: none, 3D fade, 2D fade, screen brightness, a window that cuts out the middle, a 2D tint, and then sprites, film, text box, map, story, circle, pockets and shutter |
| DS Y | What the game leaves out: nothing, what fails the box test of the DS, what its own 4:3 test calls invisible, or the same with a limit that the app knows |
| DS Select | 3D on both LCDs, each drawn every other frame and kept with display capture |
| DS Start | Opens and closes a flat menu |
| DS A | Returns to the starting frame |

What a wider view has to get right:

- The island, the sea, the pier and the log continue beside the old picture. The trees, white balls and gold and teal posts stand there.
- The hearts bar starts at the very first pixel of the LCD. It stays in the middle picture and is not repeated in the sides.
- The sky of the shore is one flat 3D picture that is exactly as wide as the LCD. The 3D fade is another one.
- The backpack is a flat 2D page. It stays 4:3.
- With its own 4:3 test the game leaves out most of what stands in the sides. The emulator cannot bring that back.
- With the last choice of DS Y the game does the same, but the limit is one number inside of an instruction, and [wide3d.txt](../../app/src/main/assets/wide3d.txt) names it. Nothing is missing then. The build script finds the address and prints the line. If a change to the scene or the toolchain moves it, copy the new line to the list.

The last eight effects and the last two views are what went wrong in real games with earlier versions of Wide 3D:

- **Sprites.** Two of the four balls stand on the borders of a 4:3 view and two outside of it. All are whole. Their matrix makes them flat, so it has no perspective of its own.
- **Film.** A window hides the first and the last column of the LCD, as games do in film scenes. The world goes on at both sides.
- **Text box.** One can see through it. It ends on the LCD and is not repeated beside it.
- **Map.** A 2D page with a torn edge covers the upper lines, and the game shows no 3D there. The world goes on beside it without black stripes.
- **Story.** One flat 3D picture hides the whole world. The sides are black.
- **Circle.** Black with a round hole. The D-pad moves the camera and makes the hole larger or smaller. Where black reaches a border of the LCD, that side is black. A hole that is wider than the LCD opens the sides.
- **Pockets.** A menu covers everything except the first and the last column of the LCD, because a window of the DS cannot include the last one. The sides are black.
- **Shutter.** The same circle as many games make it: a window with other borders in every line, and a black layer outside of it. It is a little wider than the LCD and goes on beside it in its shape.
- **3D picture.** A painted sky behind the world goes on like in a mirror.
- **Dark room.** Everything around a small room is black, and only a shelf reaches beyond the LCD. The shelf is whole. Both walls are drawn twice, the second time where the depth is equal, so no gold of the first coat is left. This one is about the renderer and also happens without Wide 3D.

`python -B tools/widescreen/scene_test.py emulator-5554` plays these ten and the known limit in the simulator and checks the sides. It needs `ANDROID_HOME`, the debug app and a display of 1920×1080 pixels. The first version of Wide 3D fails eight of the first ten checks. The published part 2 of Milestone 6 fails the next six. The published update 2 of Milestone 5 fails only the check with the known limit.

## Prism Studio

Run `python tools/panel-test/build.py --studio` with the same NDK. Copy **Studio.nds** to the DS folder. This scene is for sharper textures and, later, for light. The other scenes are unchanged by it.

The upper LCD is a room with small, coarse pictures, like the textures of many DS games. They have what filters for textures often get wrong:

| Picture | What a filter has to get right |
| --- | --- |
| Eye | Curves, and a thin dark line above them |
| Sign | Letters that are one pixel thick |
| Dots | Single dots, thin lines at several angles, and a color mixed from two others like a chessboard |
| Sky | A gradient must not turn into stripes |
| Film | It can show something new in every frame |
| Tree | Cut out, with thin branches. The trunk ends at the lower edge, and the picture is set to repeat, so nothing of the trunk may show up above the crown |
| Crate | Each side shows one quarter of a sheet, right up to its edge |
| Two plates right of the crate | Each one takes its color from the corner of a single texel. Its neighbors are holes for one and red for the other |
| Floor and carpet | Repeated and mirrored without seams |
| Glass, lamp and its glow | Transparency, and colors that change |
| The label "Flat 1:1" | Drawn with the 3D hardware, but flat and in its own size, like the numbers of a score. It must keep its pixels. The large one below is the same picture enlarged |

The walls, the ball and the column have no texture. They are for shadows in corners and for light along edges. The last view, DARK, looks at a floor that ends in the dark, as in a few games. No line of light may show where it ends.

| Input | Effect |
| --- | --- |
| DS X | Starts and stops the film |
| DS Y | Next view. Each one is close to one of the pictures |
| DS B | The eye blinks and the lamp changes its colors |
| DS Select | Rewrites every texture and palette at another VRAM address. The picture must not change |
| D-pad, L, R | Moves the camera |
| DS A | Returns to the starting frame |

The art is original and drawn by `studio_art.py`, which needs NumPy and Pillow. `studio.bin` holds its DS versions so the ROM builds without them.

## Prism Letters

Run `python tools/panel-test/build.py --letters` with the same NDK. Copy **Letters.nds** to the DS folder. This scene is for smooth letters. The other scenes are unchanged by it.

It writes text in three fonts of its own. They also lie in the files of the ROM, packed in the ways DS games do it, because the app reads them there:

| Font | Where it is on the screens | How it lies in the ROM |
| --- | --- | --- |
| Thin, one color | On the lower LCD: three lines on a gradient, the number and the buttons | Three packed files with the size, the widths and the pictures |
| Soft edges in two shades | On cream paper, on dark, and in the box on the upper LCD, which is written letter by letter over the 3D world | Nintendo's font format, in an archive, packed |
| With a shadow | The last line on the gradient, and the name above the box | Nintendo's font format |

The title PRISM LETTERS is a picture and no font, so it always has to keep its squares.

| Input | Effect |
| --- | --- |
| Next text or DS Y | Writes the next of three texts |
| Play or DS X | Turns the crystal and lets the number run |
| Light or DS B | Makes both LCDs darker, then brighter, then normal |
| Reset or DS A | Returns to the start |

The fonts are original and come from `letters_art.py`, which needs NumPy and Pillow. `letters.bin` and `letters.files` hold them so the ROM builds without these. `python -B tools/letters/scene_test.py SERIAL` plays the scene in the simulator and checks every letter.

## Off Test

Run `python tools/panel-test/build.py --off` with the same NDK. **Off.nds** is the panel test with one more rule: DS X switches the DS off, like a game that offers to save and switch off. `tools/states/resume_test.py` uses it to check that nothing continues after that.
