# Twinleaf game profiles

Open the tabs of a game, either in its menu while it runs or in the library. Every choice that belongs to one game goes into its profile at once, and **System → Game profile** exports, imports or resets it. For a running game a choice counts at once, for the others from the next start. R3 is a temporary swap. The ROM is never modified.

The supplied [test profile](panel-test.json) targets the exact original Panel Test binary published in the Milestone 1 release. Copy the JSON to Android storage, choose the matching game and press **System → Game profile → Import**. It replaces the profile of this game at once. The full SHA-256 of the decompressed game, four-byte game code (non-alphanumeric bytes normalized to #), final region character and header byte 0x1E must match. Generic homebrew is distinguished by digest. Another build of Panel Test needs its own profile.

## Format

Use [schema.json](schema.json). A v2 document is bounded to 16 KiB on import. Unsupported fields and unsupported versions are rejected. v1 uses deadZonePercent instead of deadZone and has no overrides. The reader migrates that field on import. The supported camera rule and `assetPackId` are described below. Other camera rules and all patch IDs are stored but stay inactive.

The emulator uses existing global display and gamepad settings, then applies the matching profile's values and finally its overrides. Missing layout and steering fields default to Classic and normal game controls. Values and overrides share these units.

| Field | Meaning |
| --- | --- |
| layout | 0 Classic, 1 Touch Focus |
| steering | 0 controller, 1 left stick to stylus |
| centerX, centerY | DS pixels, default 128 and 96 |
| radius | DS pixels, default 64 |
| deadZone | Percentage of radial travel, default 12 |
| curve | Response exponent times 100, default 100 |
| cursor | 0 controller, 1 right-stick cursor |
| press | 0 R2, 1 L2, 2 R1, 3 L1 |
| pad | 0 off, 1 hold L2, 2 hold R2 |

Use different press and pad triggers. Direct touch takes priority. Let the stick return to neutral before resuming synthetic touches. Steering is opt-in because different games use different origins and gestures.

## Milestone 3 graphics fields

The version 2 schema adds three optional fields. Existing profiles keep their global video settings. A local override of zero explicitly follows the global setting even when the imported profile requests a specific renderer or filter. Resetting that row removes the local override.

| Field | Values |
| --- | --- |
| scale3d | 0 follows global video. 1 through 8 select the native GL renderer and its 3D scale on OpenGL ES 3.1 or newer. |
| topFilter | 0 follows global filtering, 1 nearest, 2 linear, 3 sharp. Applies to the logical top DS LCD. |
| touchFilter | Same values, for the logical touch LCD. The filter follows the LCD on swap. |

`widescreen` followed in Milestone 4: 0 is off, 1 is 16:10 and 2 is 16:9. It only does something for a [game version with a patch](../WIDESCREEN.md), and 2 means 16:10 where 16:9 is not possible. The profile contains no address or value of the patch. Milestone 5 added 3, **Wide 3D**, which works with every game and needs OpenGL ES 3.1. A build from before Milestone 5 refuses a profile with the value 3.

`large` and `turn` followed with [one panel](../MILESTONE-6.md#one-panel) in Milestone 6. They only count while both screens share one panel. `large` says which screen is the large one, 0 for the top screen and 1 for the touch screen. `turn` turns both screens clockwise: 0 is upright, 1 is 90°, 2 is 180° and 3 is 270°. An older build refuses a profile with one of these fields.

`textures` followed with [sharper textures](../MILESTONE-7.md#sharper-textures) in Milestone 7: 0 is Original, 1 is Smooth and 2 is Sharp. It needs OpenGL ES 3.1. With 1 or 2, a 3D resolution of 0 becomes 4× OpenGL when global video uses the software renderer, as with an HD pack. A build from before Milestone 7 refuses a profile with this field.

`shadows` followed with [soft shadows](../MILESTONE-7.md#soft-shadows): 0 is Off, 1 is Soft and 2 is Strong. `rim` followed with [rim light](../MILESTONE-7.md#rim-light) and `sun` with [sun shadows](../MILESTONE-7.md#sun-shadows). Both have the same three values. The same rules count for all of them as for `textures`.

`letters` followed with [smooth letters](../MILESTONE-8.md#smooth-letters) in Milestone 8: 0 is Original, 1 is Smooth, 2 is [Remastered and 3 is Re-Game](../MILESTONE-8.md#remastered-and-re-game). The same rules count for it, and it only shows at a 3D resolution of 2× or more. A build from before Milestone 8 refuses a profile with this field, and a build from before its part 3 refuses 2 and 3.

The optional [Prism Ridge profile](prism.json) requests 2× internal 3D, Sharp on the top LCD and Nearest on the touchscreen. It matches only the supplied build of Prism.nds. On devices without ES 3.1 the scale request remains in the profile but stays inactive. The existing [Panel Test profile](panel-test.json) still belongs to Twinleaf.nds.

Original is a temporary comparison switch in the Graphics tab. It requests native 1× software rendering with nearest sampling on both LCDs. Enhanced restores your saved choices. Neither action changes profile JSON, controls, display assignment or touch mapping. Original also disables the Horizon camera for the current comparison.

## HD packs

`assetPackId` names an installed [HD pack](../packs/README.md) for the same game. The profile does not contain the pack. If the pack is not installed, the game keeps its original art and says so when it starts. With a pack, a 3D resolution of 0 becomes 4× OpenGL when global video uses the software renderer.

The [Prism Gallery profile](gallery.json) selects `prism-gallery-hd` with 4× 3D and the Sharp filter on both LCDs. It matches only the supplied build of Gallery.nds.

## Prism Horizon

[The sample profile](horizon.json) sets `cameraRule` to `prism-horizon-v1` for TLWE, region E, revision 0 and a single SHA-256 pinned in HorizonCamera.kt. The known ID is rejected with any other key. An absent or unknown ID requests no camera. The Graphics camera choice changes the saved rule when you select Save & play. Nothing in the JSON supplies an address, opcode or shader.

The opt-in ARM9 program reserves a word next to its pen data and writes RDY1 every frame. The emulator thread adds a fixed conditional reply through the existing core code engine, preserving the user's list. The reply applies only to that word when it matches and expires when consumed. The guest chooses a 3/4 horizontal projection scale before clipping. The DS framebuffer carries the wider view in its usual 256×192 pixels. On the upper LCD, the GLES vertex shader checks the guest's three HUD lamps on the actual queued texture. Only the matching gameplay frame uses the alternate 16:9 rectangle. Menus, scripted shots and unmarked frames keep their original geometry.

The wide pass supports Nearest, Linear and Sharp. A different inherited global filter uses Nearest for this pass. The 16:9 fit respects cutouts, panel trim and stacked slots and takes precedence over integer scaling for the world. The other LCD keeps its 4:3 viewport and existing filters. It receives normal DS pen coordinates. The guest converts its chart back to the wider world. No ROM, save file or emulator submodule is patched.
