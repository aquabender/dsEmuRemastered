# Milestone 7 · Sharper textures and light

**Status: the owner gave the go-ahead on 2026-12-29. All four parts are built, tested in the simulator and published as a [pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m7-debug). The owner confirmed them on their Thor.**

## What it adds

| Part | What you see | State |
| --- | --- | --- |
| 1. Sharper textures | Coarse pictures on 3D surfaces get clean edges and curves, without an HD pack | Done, confirmed on the Thor |
| 2. Soft shadows in corners | Places where surfaces meet get a little darker, also known as ambient occlusion | Done, confirmed on the Thor |
| 3. Rim light | A thin light along the edges of figures and objects | Done, confirmed on the Thor |
| 4. Sun shadows | Things throw a shadow on the ground. It may not look right in every game | Done, confirmed on the Thor |

Each part has its own switch in the Graphics tab.

## Rules

- It works with what any DS game sends to the 3D hardware. There is no list of games.
- Everything is off at first. While it is off, the picture stays the same as before, pixel by pixel. Original stays one press away.
- The 2D layers of a game stay untouched. That is where most menus and texts are. What a game draws flat with the 3D hardware, in its own size, stays as it is too.
- The images of an HD pack always come first.
- The method and the code are our own. The game file, the memory of the game, save files and states do not change.
- The new pictures are made on the device while you play. They are not saved and not sent anywhere.
- The numbers of the simulator say nothing about the speed on the Thor. Only what the owner reports from there counts.

## Sharper textures

A texture is the picture on a 3D surface. DS textures are small, mostly 16 to 128 pixels wide, and a DS shows their pixels as squares. A higher 3D resolution only makes these squares cleaner. This part draws every texture again with four times the width and height.

| Choice in Graphics | What it does |
| --- | --- |
| Original | The squares of the DS |
| Smooth | Edges run as lines and curves, with soft borders |
| Sharp | The same with crisp borders |

**How a new picture is made**

1. Old art often mixes two colors with a chessboard or a net of single pixels. Such an area gets the mixed color. Stripes stay stripes, and a pattern of holes stays one.
2. For every spot, the filter finds out which way the borders run there. Then it mixes colors along the border and hardly across it, so that stairs become lines. It looks further along a border that runs straight on. Where there is no direction, as at a single dot, it only looks at the closest pixels, so that dots and small letters stay.
3. Colors stay between those of the pixels around a spot. So there are no bright rims, and a plain surface keeps its exact color.
4. Sharp then makes the way from one color to the next short again. It leaves gradients and very small differences alone, because they would turn into stripes.
5. Transparency is treated apart from color. The outline of a tree or a fence gets as clean as the borders inside, and no color of hidden pixels shows up.

**Edges of a texture.** Ground and walls often repeat one small picture. The filter looks across its edge to where the picture goes on, so that no seam appears. If the opposite edges do not belong together, as with a tree whose trunk ends at the lower edge, it stays on its own side.

**Several pictures on one texture.** Games often keep them side by side, and a filter would mix them where they meet. So the app compares all surfaces of a frame. Where another one with the same texture goes on, the picture goes on too. Where none does, the surface ends together with its picture. Near such an end it only shows colors that its own part of the texture has, so no thin line of the next picture appears.

**While you play.** The app already finds every texture in the video memory by its content, for HD packs. Now it also gives the new ones to other threads, and the game goes on with the original until the new picture is there. That should take a few frames. A picture that was made once stays in memory as long as there is room.

**What keeps its squares**

- Textures that show something new all the time, such as a film. They would never be ready in time. A picture that comes back again and again gets its new version after a moment.
- Textures wider or higher than 512 pixels. From 256 on, the new picture only has twice the size.
- Flat pictures in their own size, see the rules above.

**What does not get better.** Where a game puts two ground pieces with different pictures side by side, the DS shows a break. It stays, and it can stand out more, because the squares around it are gone.

It needs OpenGL ES 3.1, like a higher 3D resolution. If the software renderer is set for all games, the choice also switches this game to OpenGL with 4×, as HD packs do.

## Light

The DS has light for its 3D models, but no shadows between them. The other three parts add some. Each one is off at first and has the choices Off, Soft and Strong. They can all be on together, also with sharper textures, an HD pack or a wide picture.

**How they get into the picture.** The renderer draws everything that is not see-through first. After that it knows how deep every pixel lies, and the light is added. Then come water, glass, the game's own shadows and everything else that is see-through.

**What gets no light**

- The 2D layers, and what a game draws flat with the 3D hardware, such as numbers and letters. That is drawn after the light, so it does not throw a shadow either.
- See-through surfaces, and the parts of a figure that use a see-through picture.
- A scene without perspective. There is no distance in it.
- What is very far away. The light ends at four times the distance of most of the ground, and at three times for something upright, such as a painted sky.

They need OpenGL ES 3.1. If the software renderer is set for all games, each choice also switches this game to OpenGL with 4×, as sharper textures do.

If the graphics chip of a device refuses one of the new shaders, the game goes on without that part. At the end of the System tab, **Last problem** then has the reason, in the words of the chip's driver.

## Soft shadows

Where two surfaces meet, less light arrives. A DS does not know that, so a crate looks as if it hangs over the floor. This part darkens the corners of rooms, the foot of walls and the ground under things. Strong is about one and a half times as dark as Soft.

1. A depth is not a distance yet, and no game says how one turns into the other. But the corners of its surfaces have both. Where a game sorts by distance, as both games of the owner do, the depth is the distance itself. For all others the app looks for the rule that fits most of the picture.
2. The app works out which way the surface under a pixel faces, and looks at 12 places around it, up to 14 pixels of the DS away. The more of them stand out in front of the surface, the darker it gets.
3. The places are turned from pixel to pixel, and then the result is smoothed along each surface, but not across its edges.

## Rim light

A thin line of light along the edges sets figures and objects off from what is behind them. Strong is twice as bright as Soft.

1. The light comes from above and a little from the left. The app looks up to two pixels of the DS that way. If the surface ends there and something further away follows, the pixel gets light.
2. A floor also gets further away from pixel to pixel, but evenly, so it gets none. Neither does water where it meets the horizon. Blades of grass and leaves get none either, because they would be nothing but edge.
3. The brighter a color already is, the less light it gets. So white stays white and nothing turns into a glare.
4. A very dark surface gets hardly any light, and a black one gets none. Some games let a floor end in the dark, and a bright line would show where that is.

## Sun shadows

A sun stands over the scene, and things throw a shadow on the ground and on each other. Strong is about one and a half times as dark as Soft.

**Where the sun is.** Hardly any game says where its sun is. So it always stands behind the left shoulder of the player at first, about halfway up. When the camera turns, it stays where it is in the world. A new scene starts with the sun behind the left shoulder again. Some games draw a 3D world for both screens by turns. Then each screen has its own sun.

**Which way is up.** No game says that either, so the app finds it out from what the game sends for every frame:

1. Each thing comes with three axes. Most things stand upright, so nearly all of them share one axis, and a good part of the ground faces that way. This is up.
2. Where the things do not agree, up is the way that most of the ground faces. A small change of the ground does not move the sun, and a larger one moves it slowly.
3. The axes also tell how the camera turns from one frame to the next, and how wide its lens is.
4. In a few games the world rolls below the player like a log, as in Animal Crossing. The ground turns there, but the camera does not. The app notices that, and the sun stays where it is.

**How the shadows are made**

1. The app keeps every surface that a game sends for a frame, before the DS leaves out what the player does not see. So a tree beside the picture still throws its shadow into it.
2. These surfaces are drawn once more as the sun sees them. Leaves and fences keep their holes.
3. What the sun does not see from there lies in the shadow. Surfaces that face away from the sun stay as the game shows them, because games have their own light for that.
4. Most walls of a room only have an inner side, and the sun shines through them. If walls with two sides keep nearly all of it out, it shines through those as well. If other things do that, as in a scene below a deck, the shadows fade away, because the whole picture would only get darker.

**What it cannot do.** This is why it may not fit every game:

- The app does not know about night, houses and caves. The sun shines there too.
- What a game does not send throws no shadow. Many games leave things out as soon as they are outside of the picture. Then their shadow goes with them.
- The round shadows that many games put under their figures stay, next to the new ones.
- A figure or a tree that is a flat picture throws the shadow of a flat picture.

## Steps

1. **Test scene.** Own art with curves, letters, single dots, gradients, cut-out plants, a sheet with several pictures, repeated ground, moving textures and flat pictures. It has a room with corners and objects too, for the light later.
2. **Filter,** with tests for each promise above.
3. **Textures in Graphics,** in a running game and in the library.
4. **Tests** of pictures, speed and everything that worked before. Then the owner's two games in the simulator.
5. **Soft shadows, rim light, sun shadows,** one after the other, each with the same steps.
6. **One build with all four parts to the owner.** They approved it, and it is published. Their Thor decided about speed, and it passed.

## Done when

| Check | State |
| --- | --- |
| With everything off, all older test scenes look the same as before, pixel by pixel | Done in the simulator, against the release before it |
| Every texture format of the DS works, with repeated, mirrored and cut-out pictures | Done in the simulator, with the native test |
| The sun stays where it is while the camera turns, also where the world rolls below the player | Done in the simulator, with the native test and with recorded walks in both games |
| Skies, horizons, closed rooms, menus and texts get no wrong light | Done in the simulator, with four own scenes |
| The light works with a wide picture, with 3D on both screens and with an HD pack | Done in the simulator |
| Letters, dots and gradients stay what they are, and repeated ground has no seams | Done in the simulator, with the native test |
| 2D layers and flat pictures in their own size do not change | Done in the simulator, with Prism Studio |
| The images of an HD pack come first | Done in the simulator, with Prism Gallery |
| A change shows at once in a paused game, and it is still there after a restart | Done in the simulator |
| The game keeps its speed in the simulator, also while new textures arrive | Done in the simulator: 60 pictures a second with every choice and with everything at once |
| Both games of the owner run with it in the simulator without a fault in the picture | Done, in 12 saved places |
| The owner tries it on the Thor | [Passed](TESTS.md#thor-verification-14), all six checks |

## Update 1 · a faster emulator

The owner chose this on 2026-12-29, after Milestone 7 had passed on their Thor. The emulator inside the app is written in C++. Android's tools compile that part of a debug app without any optimization, and every build so far was made that way. Now it is compiled as for a finished app. The update is published as a [pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m7-update-1-debug), and the same code was [measured on the owner's Thor](TESTS.md#on-the-thor-in-the-test-app): in their two games, the whole device uses 22 to 33 percent less power, and fast forward is 2.7 to 3.6 times as fast. After 8 minutes in Phantom Hourglass with everything on, the processor is at 50 °C instead of 64 °C.

A game then needs less work of the processor for the same picture. Nothing else is meant to change: same pictures, same settings, same states and profiles.

The owner answered five questions before the work began:

| Question | Their choice |
| --- | --- |
| What is it for? | A cooler device and a longer battery. All settings stay as they are |
| How much of the app? | Only the emulator, with the optimization that finished apps normally use. Menus and library stay a debug build |
| Should the menu show what a game costs? | Yes, in **Graphics → Speed**: processor time per picture, power and the temperature of the battery |
| For which processors? | All three kinds in one file, as before |
| How to compare it on the Thor? | With fast forward on Max, once before the update and once after it |

**What could go wrong.** An optimizing compiler relies on code that follows the rules of the language. Code that breaks them can work for years without optimization and then fail with it. The core does not have to be checked for that, because the finished app of melonDS is compiled like this. The files of this project had to be:

1. Every value that two threads share is guarded, or made for that. Seven switches of the emulation thread were not, for example the one for fast forward. Now they are.
2. The compiler looks for faults by itself, with all its warnings and with its slower analysis.
3. Two builds for the simulator end the app as soon as code of this project does something that the language does not define. They ran the tests of the pictures and played in the owner's two games. One place showed up. It came from the core, does no harm on the processor of the Thor and is corrected.
4. Then every other test runs with the real build.

**How the numbers in the menu are made.** The app looks once a second at the processor time that Android has counted for it, at the pictures since then and at the battery. A second with a pause or with fast forward in it does not count, and the menu shows the last minute at most. Android gives the current of the battery in microamperes. Some devices give it in milliamperes or with the other sign, and the app understands these too.

**How to compare two builds.** Fast forward on **Max** runs the game as fast as the device can. The speed display then shows how many pictures it makes in a second. A faster emulator makes more of them in the same place of the same game, with the same settings.
