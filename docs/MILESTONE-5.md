# Milestone 5 · Widescreen without a patch

**Status: approved by the owner on 2026-12-25, built, tested in the simulator and published. On 2026-12-26 the owner reported wrong sides in Phantom Hourglass on their Thor. [Update 1](#update-1) fixes them. It was published the same day as a [pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-update-1-debug) and the owner confirmed the fixes on their Thor, on land. [Update 2](#update-2) fixes what showed up with Animal Crossing: Wild World on 2026-12-27. It was published the same day as a [pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-update-2-debug), and the owner confirmed it on their Thor, except for trees and bushes that vanish in Phantom Hourglass. [Update 3](#update-3) fixes that and was published as a [pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-update-3-debug) on 2026-12-27 as well. It is tested in the simulator only, and there is no report from a Thor yet.** The results are in the test reports of the [first version](TESTS.md#milestone-5--widescreen-without-a-patch), of [update 1](TESTS.md#milestone-5-update-1--phantom-hourglass), of [update 2](TESTS.md#milestone-5-update-2--animal-crossing) and of [update 3](TESTS.md#milestone-5-update-3--a-lost-place-and-missing-trees).

The goal is a wider 3D view in games that have no widescreen patch, on the touch LCD as well as on the upper one. The owner asked for it with The Legend of Zelda: Phantom Hourglass, which shows its 3D world on the touch LCD.

## How it works

A DS game sends the hardware more of its world than fits on the LCD, and the hardware cuts off what lies outside. The emulator can move the cut outwards. It then draws the picture 342 instead of 256 pixels wide, which is 16:9 at the same height.

- The middle 256 pixels are the picture the game asked for. Health bars, maps, text and every other 2D layer stay there and are not stretched.
- The 43 pixels on each side show more of the 3D world.
- The game knows nothing about it. It reads back only the middle, and touch stays exact because the middle keeps its place and size.

The idea comes from [WideMelon](https://github.com/pruefsumme/widemelon) (GPL-3.0-or-later). WideMelon widens games that show 3D on the upper LCD. The touch LCD, games that show 3D on both LCDs, and the rules for skies, fades and flat menus are this project's own work.

## Where it shows

The Thor's upper panel is 16:9 and has room for it. The lower panel is almost square, so the picture there stays 4:3. A game with its 3D world on the touch LCD needs that LCD on the upper panel, which R3 and Touch Focus do.

## Rules

- Off by default. It is a profile setting, like the patches of Milestone 4, and Original shows the untouched picture.
- The middle of the picture must show the same as with the feature off. The plan said pixel by pixel. That holds for the other LCD and for everything in 2D. 3D surfaces that cross the old border are now cut further out, which changes their shading a little.
- The sides stay black when there is nothing to show, for example in 2D menus and videos. They must not flicker.
- It needs the OpenGL renderer. The software renderer stays 4:3 and the app says so.
- Off in RetroAchievements hardcore mode, like the patches.
- The core submodule stays unmodified, and no commercial games or captures from them go into Git.

## Steps

1. **Test scene.** An original program with its 3D world on the touch LCD, objects that react to the pen, a HUD in the corners, three ways of leaving out objects outside the camera, a fade, and a mode with 3D on both LCDs.
2. **Renderer.** Cut at the wider edge, draw into a wider picture and give the game only the middle.
3. **Both panels.** Show the sides wherever the LCD with the 3D world is on a panel with room, with touch and layouts unchanged.
4. **3D on both LCDs.** Such games draw each LCD every second frame. Keep the sides of each picture until the next one.
5. **Profile and Graphics.** One setting for every game, next to the patches, with a line that says what it is doing.

## Done when

| Check | State |
| --- | --- |
| The middle of the picture is the same as with the feature off | Yes, apart from small differences in shading. The report has the numbers |
| Circles stay round in the sides, and the HUD keeps its place and shape | Yes |
| Pen taps hit the right object on the touch LCD | Yes, on both simulated panels |
| No flicker with 3D on both LCDs, in fades and in menus | Yes |
| Save states, rewind, reset, sleep and wake, HD packs and R3 work with it | Yes |
| The other test games are pixel-identical to before with the feature off, and frame pacing does not change | Yes. The pacing was compared while other programs used the PC |
| The owner tries it on the Thor, with Phantom Hourglass if they have it | First version: the sides are wrong on land, and the game is fine with widescreen off. Update 1: [passed on land](TESTS.md#thor-verification-4). Update 2: [passed](TESTS.md#thor-verification-7), except for trees and bushes that vanish. The Temple of the Ocean King, other islands, the sea and update 3 are open |

## Update 1

The owner supplied their own copy of the USA version for tests in the simulator. It stays outside of the repository. The first version had these faults there, and [Prism Isle](../tools/panel-test/README.md#prism-isle) now shows each of them without the game:

| On land in Phantom Hourglass | Reason | Now |
| --- | --- | --- |
| Bushes were cut at the old border, or missing beside it | They are flat sprites. The app took them for a part of the display, like a health bar | The app also looks at the projection of the scene, so they are a part of the world |
| Film scenes had black sides | The game hides one pixel at each border there, and the app took that for a closed window | Up to four hidden pixels do not count |
| Text boxes showed up a second time at the sides | The app took them for clouds, which go on beside the LCD | A layer that ends before the border on most of its lines ends there |
| The sides stayed bright when the picture closes in a circle at a door | The black mask around the hole was mirrored, or cut at the old border | The sides go dark together with the picture |
| Pages of a story were smeared over the sides | A flat picture as wide as the LCD was always stretched | It ends on the LCD if it hides the world |
| Black stripes beside the map that slides over the world, and smeared colors when it covers all of it | A few empty pixels at its torn edge counted as a closed window | The world goes on beside the map, and the sides are black once it covers the picture |

![Prism Isle in the first version and with update 1](avd/isle-sides.jpg)

None of this needs numbers for one game, so other games gain from it too.

## Update 2

The owner asked for tests with more games that have no patch, and supplied their own copy of Animal Crossing: Wild World (USA, Rev 1). It stays outside of the repository too, and it was played in the simulator only. [Prism Isle](../tools/panel-test/README.md#prism-isle) now shows each of these faults without the game:

| In Animal Crossing | Reason | Now |
| --- | --- | --- |
| When the map or the pockets opened, the sides showed the world for seven more pictures and then plain blue for nine, a quarter of a second in all | The window of the menu cannot include the last column of the LCD. The app took this one column for an open view | More than four columns count as a view, so the sides turn black together with the LCD |
| At every door the picture closes in a circle. For six pictures the world stood beside its black corners, with a dark line at the old border | The circle in Phantom Hourglass is a 3D picture. This game makes it with a window of the DS, and the app took the black around it for a part of the display that ends on the LCD | The app works out the circle from its arcs in the corners. It goes on beside the LCD in its shape, when it closes and when it opens |
| In the dark observatory a bookcase was cut at the old border | The sides only opened if there was a lot to see | If everything around the scene is black, the smallest thing opens them |
| In the player's house a bright wedge of a wall was left over, most of it beside the LCD. In Phantom Hourglass the shadows of Link and the fairy were missing in places, and the dark edges of caves were jagged | Games draw a surface a second time where the depth is the same. The DS allows a small difference there, and the OpenGL renderer allowed none | The renderer allows the same difference as the DS. This also helps at 4:3, whenever the app draws 3D with OpenGL |

![Prism Isle in the published build and with update 2](avd/isle-sides-2.jpg)

The last fault is older than this project. It is in the core of melonDS too.

None of the fixes is made for one game. They go by what a game draws, and the app does not ask which game is running. Other games can still show faults of their own, because only these two have been tried.

## Update 3

On 2026-12-27 the owner tried update 2 on their Thor. One thing about Wide 3D was still wrong: "Bushes and trees still kinda disappear when I go to certain positions in zelda phantom hourglass."

This one is not a fault of the app's drawing. The game itself leaves out what lies outside of its own 4:3 view, with a margin that is too small for a wide view:

| In Phantom Hourglass | The game sends | With update 3 |
| --- | --- | --- |
| What stands on the map: trees, bushes, rocks, pieces of walls | Its own view and one square of the map more on each side | Three squares more on each side |
| Characters, animals and things that move | What touches its own 4:3 view | What touches the 16:9 view |

So a tree near the left border was missing until most of it should have been visible. The emulator never got it, and no rule about drawing can bring it back.

The app now has a second list of numbers, [wide3d.txt](../app/src/main/assets/wide3d.txt). Each line belongs to one version of one game and names the places in memory where the game keeps the limits of its own view. While Wide 3D is on, the app moves them outwards. That uses the tested way of [Milestone 4](MILESTONE-4.md): the numbers are only written if everything around them is what the list expects, Off and Original put the game's own numbers back, saved states never contain the others, and hardcore mode does not allow them. The numbers are this project's own work.

**This is the first part of Wide 3D that is made for one game.** The way is the same for every game, the numbers are not. Each game has its own rule for what it sends, so each needs its own line, and finding it takes a copy of that game. The list has one commercial game so far, Phantom Hourglass (USA). Its European and Japanese versions are not covered. A game without a line works as before.

[Prism Isle](../tools/panel-test/README.md#prism-isle) has a limit of the same kind and a line of its own, so the test needs no commercial game.

## Limits to expect

- In Phantom Hourglass a closing circle can be cut straight at the old border by up to six pixels for one game frame, a thirtieth of a second.
- In the dream at the end of the first film of Phantom Hourglass, a thin stripe of blue sky stands at the far left and right. The tunnel of the game ends there, four DS pixels before the edge of the wide picture. Update 2 shows the same.
- A circle that is made with a window is only known from its arcs on the LCD. While it just touches the left and right border, its edge can look a little straight there. If the black around a circle is a plain 2D layer without a window, the sides stay bright until the circle has left the borders. Neither of the two tested games does that.
- A game decides which objects it sends. If it leaves out what lies outside 4:3, the sides are partly empty there, or things pop in late. The app cannot see that from the outside. [Update 3](#update-3) moves this limit, but only in games that are on its list.
- The DS draws at most 2,048 polygons per frame. The sides only get what the middle leaves over, so a full scene loses objects at the sides first.
- Only 3D gets wider. Fully 2D games gain nothing.
