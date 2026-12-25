# Milestone 4 · Widescreen for commercial games

**Status: planned, not started.** The owner added this milestone on 2026-12-25 for a later commit. No commercial game has been tested yet.

The goal is a wider 3D view on the upper LCD in games the owner has dumped, for one exact game version at a time. The ROM never changes, and Original still shows the untouched picture.

## Why each game needs a patch

A DS game decides for itself how wide its camera is. [Prism Horizon](profiles/README.md#prism-horizon) was written to ask the emulator. Commercial games were not, so the emulator has to change the game's own aspect ratio in memory and then show the upper LCD wider.

The GPL-3.0 project [TWiLight Menu++](https://github.com/DS-Homebrew/TWiLightMenu/tree/f40a056d1af930adbda52850f41ef9fd3f16a059/resources/widescreen) has patches like this for the 3DS. All of them were read and classified on 2026-12-25 at commit f40a056d. None has been run in this emulator.

| Kind of patch | Patches | Games |
| --- | ---: | ---: |
| All | 542 | 200 |
| Only checks values and then replaces them ("simple") | 399 | 138 |
| Simple, and only scales the aspect ratio by 1.2, so 16:9 can be calculated | 365 | 127 |
| Needs added code or pointers | 143 | 62 have no simple patch |

The usual change is 0x1555 to 0x199A, which is 4:3 to 16:10 in 4.12 fixed point. 16:9 would be 0x1C72.

- **16:10 and 16:9:** Mario Kart DS, Super Mario 64 DS and the Pokémon games from Diamond to White 2.
- **16:10 only for now:** Metroid Prime Hunters.
- **Not in the set:** Animal Crossing: Wild World, Phantom Hourglass and Spirit Tracks.
- **Out of scope:** New Super Mario Bros., which needs a modified ROM there.

## Rules

- The game code and header checksum find a patch. The values in memory have the last word.
- Check the original value at every address before writing. If one differs, write nothing, stay at 4:3 and say so.
- A patch is a list of main-memory addresses, each with an original and a new 16-bit value. It cannot contain code or pointers.
- Change emulated memory only. Turning widescreen off or choosing Original writes the original values back.
- Off by default, and off in RetroAchievements hardcore mode, like cheats.
- No commercial games, and no captures from them, in Git.

## Steps

Each step gets its own commit.

1. **Test scene.** Write an original homebrew scene that behaves like a commercial game. It keeps its aspect ratio as 0x1555 in main memory, builds its camera from it, skips objects outside that view, draws a 2D HUD and menu, and knows nothing about the emulator. The build script makes its patch from the scene's own symbol table.
2. **Patch runner.** Check and write once per frame on the emulation thread, through the core's memory functions so the JIT notices. Report waiting, active or mismatch, and restore the originals. Test it without OpenGL, like the letter search.
3. **Wide picture for any game.** Show the upper LCD at 16:10 or 16:9 while the patch is active. Pass the state along with each frame so that none shows in the wrong shape. Keep the touch LCD at 4:3. Add a quick switch to 4:3 for menus and 2D scenes.
4. **Patches.** Convert the simple patches from the pinned commit with a script, credit the project and calculate 16:9 where possible. Or import single files only. See the decision below.
5. **Profile and Graphics.** Add a Widescreen row with Off, 16:10 and 16:9. It says whether this game version has a patch and whether the patch is active. The profile format already reserves `patchId`.
6. **Package and check.** Build the debug APK, update the test report and guides, and prepare Thor checks with the owner's own games.

Most of the work is in `MelonDSAndroidJNI.cpp`, `GameProfile.kt`, `GraphicsChoice.kt`, `ProfileActivity.kt`, `EmulatorActivity.kt`, `EmulatorViewModel.kt`, `DSRenderer.kt`, `ExternalPresentation.kt`, `RuntimeLayoutView.kt`, `ThorPanels.kt`, `ShaderProgramSource.kt` and `docs/profiles/schema.json`. `HorizonCamera.kt` shows the current path, which only Prism Horizon can use.

## Done when

- In the test scene circles stay round at 16:10 and 16:9, more of the world shows on the left and right, and the height of the view does not change.
- Off and Original look identical to a run without the feature, and every patched value is back to its original.
- A wrong game version, a changed value and a damaged patch each leave the game untouched at 4:3 with a clear message.
- Save states, reset, sleep and wake, R3, HD packs and both renderers work with it.
- The other test games are pixel-identical to before, and frame pacing does not change.
- The owner confirms at least two of their own games on the Thor. Every other game version stays marked as unverified.

## Limits to expect

- Only 3D gets wider. 2D menus, HUD and sprites on the upper LCD are stretched, and fully 2D games gain nothing.
- A game may skip objects just outside 4:3, so things can pop in at the edges.
- The DS draws at most 2,048 polygons per frame. A wider view can reach that limit sooner.
- 3D on the lower LCD stays 4:3.

## Later

Games without a simple patch need another way. Many games store the same 4:3 number, so the app could look for it in the owner's own copy, try one candidate at a time and let the owner judge the picture. That might reach Animal Crossing: Wild World and the two Zelda games.

## Decision for the owner

Before step 4, choose where patches come from:

- **Built into the app (recommended).** A supported game needs no extra file. The list holds only addresses and 16-bit numbers, and its source has the same GPL-3.0 license as this app.
- **Imported one file at a time.** The app ships without a list, and the owner finds the file for each game.
