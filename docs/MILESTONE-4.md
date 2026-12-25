# Milestone 4 · Widescreen for commercial games

**Status: built on 2026-12-25, tested in the simulator with an original scene and published as a [pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m4-debug).** It is not tested on the Thor yet, and no commercial game has been run. [The widescreen guide](WIDESCREEN.md) explains the feature and lists the games. [The test report](TESTS.md#milestone-4--widescreen-for-commercial-games) has the results.

The goal is a wider 3D view on the upper LCD in games the owner has dumped, for one exact game version at a time. The ROM never changes, and Original still shows the untouched picture.

## Why each game needs a patch

A DS game decides for itself how wide its camera is. [Prism Horizon](profiles/README.md#prism-horizon) was written to ask the emulator. Commercial games were not, so the emulator has to change the game's own aspect ratio in memory and then show the upper LCD wider.

The GPL-3.0 project [TWiLight Menu++](https://github.com/DS-Homebrew/TWiLightMenu/tree/f40a056d1af930adbda52850f41ef9fd3f16a059/resources/widescreen) has patches like this for the 3DS. All of them were read and classified on 2026-12-25 at commit f40a056d.

| Kind of patch | Patches | Games |
| --- | ---: | ---: |
| All | 542 | 200 |
| Only checks values and then replaces them ("simple") | 399 | 138 |
| Simple, and only scales the aspect ratio by 1.2, so 16:9 can be calculated | 365 | 127 |
| Needs added code or pointers | 143 | 62 have no simple patch |

The usual change is 0x1555 to 0x199A, which is 4:3 to 16:10 in 4.12 fixed point. 16:9 is 0x1C71.

337 versions of 124 games made it into the app. The rest of the simple patches name no exact version, or they also swap the pictures of the two screens.

- **16:10 and 16:9:** for example Mario Kart DS (USA, Korea), Super Mario 64 DS and Pokémon Black, White and their sequels.
- **16:10 only:** Metroid Prime Hunters and three others.
- **Not in the set:** Animal Crossing: Wild World, Phantom Hourglass and Spirit Tracks.
- **Out of scope:** New Super Mario Bros., which needs a modified ROM there.

## Rules

- The game code and header checksum find a patch. The values in memory have the last word.
- Check the original value at every address before writing. If one differs, write nothing, stay at 4:3 and say so.
- A patch is a list of main-memory addresses, each with an original and a new 16-bit value. It cannot add code or follow pointers. In Metroid Prime Hunters it also replaces two single instructions.
- Change emulated memory only. Turning widescreen off or choosing Original writes the original values back.
- Off by default, and off in RetroAchievements hardcore mode, like cheats.
- No commercial games, and no captures from them, in Git.

## What was built

1. **Test scene.** [Prism Road](../tools/panel-test/README.md#prism-road) behaves like a commercial game and knows nothing about the emulator. The build script takes the addresses for its patch from the linker map.
2. **Patch runner.** `renderer/Widescreen.cpp` checks and writes the numbers at every vblank, the moment for which the published patches were made. It uses the core's memory functions, so the JIT notices.
3. **Wide picture for any game.** `renderer/ViewShape.cpp` measures every picture. The projection matrix and the viewport say how much wider than 4:3 it was drawn, and the upper LCD follows that. The plan had a manual switch to 4:3 for menus. It is not needed, because menus, film scenes and unpatched cameras are recognized by themselves.
4. **Patches.** `tools/widescreen/convert.py` converts the published patches and proves each one against its original.
5. **Profile and Graphics.** The profile field is `widescreen`. The Graphics tab says whether this version has a patch and what the patch is doing. `patchId` stays reserved.

## Done when

| Check | State |
| --- | --- |
| Circles stay round at 16:10 and 16:9, more of the world shows, and the view keeps its height | Done in the simulator |
| Off and Original look like a run without the feature, and every number is back to its original | Done in the simulator |
| A wrong version, a changed value and a damaged patch each leave the game at 4:3 with a clear message | Done |
| Save states, reset, sleep and wake, R3 and both renderers work with it | Done in the simulator |
| The other test games are pixel-identical to before, and frame pacing does not change | Done in the simulator |
| The owner confirms at least two of their own games on the Thor | Open |

## Limits to expect

- Only 3D gets wider. 2D menus, HUD and sprites on the upper LCD are stretched, and fully 2D games gain nothing.
- A game may skip objects just outside 4:3, so things can pop in at the edges.
- The DS draws at most 2,048 polygons per frame. A wider view can reach that limit sooner.
- 3D on the lower LCD stays 4:3, so it can look narrow in a patched game.

## Later

37 published patches do not say which version they are for, among them Mario Kart DS (Europe) and Pokémon Diamond, Pearl, Platinum, HeartGold and SoulSilver (USA). The original brief asks for an exact match, so they are left out. The profile editor shows the version of the owner's copy, and with that a line can be added for it. HeartGold and SoulSilver also need a check that can switch while the game runs.

Games without a simple patch need another way. Many games store the same 4:3 number, so the app could look for it in the owner's own copy, try one candidate at a time and let the owner judge the picture. That might reach Animal Crossing: Wild World and the two Zelda games.

## Decision

The owner chose on 2026-12-25 to have the patches **built into the app**, so a supported game needs no extra file. The list holds only addresses and 16-bit numbers, and its source has the same GPL-3.0 license as this app. Importing single patch files is not part of this milestone.
