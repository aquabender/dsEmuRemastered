# Milestone 5 · Widescreen without a patch

**Status: approved by the owner on 2026-12-25, built and tested in the simulator. Not tested on the Thor or with a commercial game yet.** The results are in the [test report](TESTS.md#milestone-5--widescreen-without-a-patch).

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
- The sides stay black when there is nothing to show, for example in 2D menus and films. They must not flicker.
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
| The owner tries it on the Thor, with Phantom Hourglass if they have it | Open |

## Limits to expect

- A game decides which objects it sends. If it leaves out what lies outside 4:3, the sides are partly empty there, or things pop in late. The app cannot see that from the outside.
- The DS draws at most 2,048 polygons per frame. The sides only get what the middle leaves over, so a full scene loses objects at the sides first.
- Only 3D gets wider. Fully 2D games gain nothing.
