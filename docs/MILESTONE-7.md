# Milestone 7 · Sharper textures and light

**Status: the owner gave the go-ahead on 2026-12-29. Part 1, sharper textures, is built and tested in the simulator. Part 2, soft shadows, is being built. Nothing of this milestone is published yet.**

## What it adds

| Part | What you see | State |
| --- | --- | --- |
| 1. Sharper textures | Coarse pictures on 3D surfaces get clean edges and curves, without an HD pack | Built, no release yet |
| 2. Soft shadows in corners | Places where surfaces meet get a little darker, also known as ambient occlusion | Being built |
| 3. Rim light | A thin light along the edges of figures and objects | Planned |
| 4. Sun shadows | Things throw a shadow on the ground. The hardest part, and it may not look right in every game | Planned |

Each part gets its own switch in the Graphics tab, and each one can be released by itself.

## Rules

- It works with what any DS game sends to the 3D hardware. There is no list of games.
- Everything is off at first. While it is off, the picture stays the same as before, pixel by pixel. Original stays one press away.
- The 2D layers of a game stay untouched. That is where most menus and texts are. What a game draws flat with the 3D hardware, in its own size, stays as it is too.
- The images of an HD pack always come first.
- The method and the code are our own. The game file, the memory of the game, save files and states do not change.
- The new pictures are made on the device while you play. They are not saved and not sent anywhere.
- How much speed it costs on the Thor is not known until the owner has tried it there. The numbers of the simulator say nothing about that.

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

The DS has light for its 3D models, but no shadows between them. The renderer has some of what the other three parts need, and the rest has to be found out:

| Part | What the renderer has | What is missing |
| --- | --- | --- |
| Soft shadows in corners | The depth of every pixel | How depth turns into distance. No game says it, but the corners of its surfaces show it. The lens hardly matters, any one gives nearly the same shadows. Water and other see-through surfaces have to be drawn after the shadows |
| Rim light | Depth, and a number for the polygon of every pixel | The direction of a surface. It has to be worked out from the depth |
| Sun shadows | The corners of every polygon in the picture | Where the sun is, because no game says that. Things outside of the picture cannot throw a shadow into it |

What cannot be found out for a game stays off there. This section gets its own description when each part is built.

## Steps

1. **Test scene.** Own art with curves, letters, single dots, gradients, cut-out plants, a sheet with several pictures, repeated ground, moving textures and flat pictures. It has a room with corners and objects too, for the light later.
2. **Filter,** with tests for each promise above.
3. **Textures in Graphics,** in a running game and in the library.
4. **Tests** of pictures, speed and everything that worked before. Then the owner's two games in the simulator.
5. **Part 1 to the owner,** if they approve a release. Their Thor decides about speed.
6. **Soft shadows, rim light, sun shadows,** one after the other, each with the same steps.

## Done when

| Check | State |
| --- | --- |
| With everything off, all older test scenes look the same as before, pixel by pixel | Done in the simulator, against the newest release |
| Every texture format of the DS works, with repeated, mirrored and cut-out pictures | Done in the simulator, with the native test |
| Letters, dots and gradients stay what they are, and repeated ground has no seams | Done in the simulator, with the native test |
| 2D layers and flat pictures in their own size do not change | Done in the simulator, with Prism Studio |
| The images of an HD pack come first | Done in the simulator, with Prism Gallery |
| A change shows at once in a paused game, and it is still there after a restart | Done in the simulator |
| The game keeps its speed in the simulator while new textures arrive | Done in the simulator: 60 pictures a second with every choice |
| Both games of the owner run with it in the simulator without a fault in the picture | Done, in 12 saved places |
| The owner tries it on the Thor | Open |
