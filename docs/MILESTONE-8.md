# Milestone 8 · Smooth letters and a tab for textures

**Status: the owner answered five questions on 2026-12-29, and with that the milestone has its go-ahead. Part 1 is [published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-1-debug) since 2026-12-30. It was tested in the simulator and with five games on the owner's Thor, there in the [test app](DEVICE-TESTS.md). [Update 1](#update-1--thinner-letters) is [published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-1-update-1-debug) since the same day and makes the letters less bold. The owner's report from normal play is still open. Part 2 comes next.**

## What it adds

| Part | What you see | State |
| --- | --- | --- |
| 1. [Smooth letters](#smooth-letters) | The texts of a game get clean, round edges, without an HD pack | [Published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-1-update-1-debug) with update 1, waits for the owner's report |
| 2. Textures tab | All 3D textures that a game has shown, and an export as the start of your own HD pack | Planned, comes after part 1 |

Each part gets its own release.

## The owner's answers

| Question | Answer |
| --- | --- |
| Which part first? | The letters. They show up in the games right away, and nobody has to paint anything |
| How should the letters look? | First: the same shape as in the game, but smooth. After seeing them on the Thor on 2026-12-30, the owner did not like many of these letters and chose another look from pictures: the letters of the device's typeface with round ends, as large and as thick as those of the game. On the same day they found them a little too bold, so [update 1](#update-1--thinner-letters) made the strokes thinner |
| Where do the letters come from? | From the game file: Nintendo's common font format, which many games use, and a reader for the format of Animal Crossing. Other games keep their letters |
| What does the textures tab show? | Every 3D texture that the game has shown since the start, with those on screen first |
| What does the export give? | An HD pack as a zip that works at once. Every texture is enlarged four times by the app's own filter, with the original beside it to paint over |

## Rules

- It is off at first. While it is off, the picture stays the same as before, pixel by pixel. Original stays one press away.
- The game file, the memory of the game, save files and states do not change. The app only reads the letters from the game file, in memory.
- Letters stay where the game puts them, in the same size. Spacing, line breaks and colors stay as they are.
- A letter is only swapped if the app is sure about it. Everything else keeps its pixels.
- The letters and images of an HD pack always come first.
- The method and the code are our own. The typeface is the one that the device already has, so the app brings none along. No letters of a game go into this repository, a release or a test report.
- The choice only appears where it works.

## Smooth letters

![Texts with Original and with Smooth letters](avd/letters.jpg)

A DS writes its texts with small pictures of letters, often less than 16 pixels high. On a large panel, every one of these pixels shows. **Graphics → Letters → Smooth** draws the letters again, clear and without stairs, in the full resolution of the picture. It works with the text in menus, in speech boxes and over the 3D world, also while a text is still being written.

**How to use it**

1. Start the game and open the menu with **L3**. Go to **Graphics** and choose **Smooth** in the row **Letters**. It counts at once, and only for this game.
2. The 3D resolution has to be 2× or more. At 1×, there are no additional pixels for the edges. If the software renderer is set for all games, the choice also switches this game to OpenGL with 4×, as HD packs do.
3. The first texts can take a moment to change, because the app draws every letter when it first needs it.

The end of **Graphics** says how many letters on the two screens are smooth at the moment. **Original** in the same tab shows the game as the DS does.

**Which games have it**

The app looks into the file of the game for fonts, right after the start. It knows two kinds:

- **NFTR**, the format of Nintendo's own tools, which many DS games use. The font can be packed or lie in an archive.
- The format of **Animal Crossing: Wild World**, three files for each font.

If it finds none, the row says that the letters stay as they are. In the library, the row can only tell this after the game has run once. Five commercial games were looked at, with the owner's own copies on the owner's Thor: Phantom Hourglass, Spirit Tracks, Mario Kart DS, Professor Layton and the Curious Village, and Animal Crossing. **No other one has been tested.**

**How a letter gets smooth**

1. The app reads the pictures of the letters from the file of the game, in memory. It finds out what their colors stand for: ink, the soft edge of the ink, a shadow or a frame. A font that is not clear about it is left out. The file also says which character each picture is.
2. For each character, the app asks the typeface of the device for its outline, in the thinnest cut. It stretches the outline into the place of the game's letter and follows it with a round pen. Its size depends on the strokes of this font, so that most fonts have as much ink as they have in the game. All strokes are equally thick and end round. Where they are close to each other, the pen gets thinner, and the letter stays open.
3. Some fonts are small pictures with the numbers of letters, such as the weekdays in Animal Crossing. So the app compares first. It only takes the typeface if the letters of a font look like it, and it looks at each sign once more. What does not fit is drawn from its own pixels: with a pen that goes through every pixel of a thin letter, or with strokes that would leave the same shades as a letter with soft edges. This also happens to characters that the typeface does not have, and to all of them before Android 8.
4. In every picture, the app looks for letters on the finished 2D screens. A letter only counts if every pixel of it fits and nothing of its color touches it. Then the app takes it out, fills the place with the background and draws the new one there, in the same color, with the same shadow or frame.

Finding out how to draw a letter takes longer than drawing it, so another thread does it beside the game.

### Update 1 · thinner letters

This is [published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-1-update-1-debug).

The first letters had 13 to 19 percent more ink than those of most games, so texts looked bolder than before. The owner saw both side by side on 2026-12-30 and asked for letters that are a bit less bold. Their strokes are 18 percent thinner now. Thirteen fonts of the owner's five games were measured, and eleven of them have 0.94 to 1.01 times the ink of the game. The other two are bold in the game, and there the smooth letters are thinner than the original: the name you enter in Professor Layton (0.77) and the letters with a frame in Mario Kart DS (0.86). The [test report](TESTS.md#milestone-8-part-1-update-1--thinner-letters) has every number.

No game was changed for this. Nothing is written into the memory of the game, its file or its save.

**What keeps its pixels**

- Titles, buttons and signs that are pictures. The word "Menu" in Phantom Hourglass is one.
- Fonts in other formats, and letters that a game draws itself.
- Texts that the game fades or shows see-through, letters that touch each other, and letters that are cut off at the edge of the screen.
- Texts that are part of the 3D world.
- A shadow that a game makes by writing the same text twice. The letter gets smooth, and the old shadow stays behind it. The names of the karts in Mario Kart DS have one, so a thin dark line of old pixels stays below them.
- One letter can keep its old look for one picture, for example when a text appears.

Very small and dense signs, such as % or ½ in a small font, can look a little full.

**With an HD pack.** The letters of a pack always come first. With **Smooth**, the app draws what the pack leaves out.
