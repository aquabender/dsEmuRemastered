# Milestone 8 · Smooth letters and a tab for textures

**Status: the owner answered five questions on 2026-12-29, and with that the milestone has its go-ahead. Part 1 is built and tested in the simulator, and it passed a short check on the owner's Thor in the [test app](DEVICE-TESTS.md). It is not published yet.**

## What it adds

| Part | What you see | State |
| --- | --- | --- |
| 1. [Smooth letters](#smooth-letters) | The texts of a game get clean, round edges, without an HD pack | Built and tested, not published yet |
| 2. Textures tab | All 3D textures that a game has shown, and an export as the start of your own HD pack | Planned, comes after part 1 |

Each part gets its own release.

## The owner's answers

| Question | Answer |
| --- | --- |
| Which part first? | The letters. They show up in the games right away, and nobody has to paint anything |
| How should the letters look? | The same shape as in the game, but smooth. No other font |
| Where do the letters come from? | From the game file: Nintendo's common font format, which many games use, and a reader for the format of Animal Crossing. Other games keep their letters |
| What does the textures tab show? | Every 3D texture that the game has shown since the start, with those on screen first |
| What does the export give? | An HD pack as a zip that works at once. Every texture is enlarged four times by the app's own filter, with the original beside it to paint over |

## Rules

- It is off at first. While it is off, the picture stays the same as before, pixel by pixel. Original stays one press away.
- The game file, the memory of the game, save files and states do not change. The app only reads the letters from the game file, in memory.
- Letters stay where the game puts them. Spacing, line breaks and colors stay as they are.
- A letter is only swapped if the app is sure about it. Everything else keeps its pixels.
- The letters and images of an HD pack always come first.
- The method and the code are our own. No letters of a game go into this repository, a release or a test report.
- The choice only appears where it works.

## Smooth letters

![Texts with Original and with Smooth letters](avd/letters.jpg)

A DS writes its texts with small pictures of letters, often less than 16 pixels high. On a large panel, every one of these pixels shows. **Graphics → Letters → Smooth** draws the same letters again with round edges, in the full resolution of the picture. It works with the text in menus, in speech boxes and over the 3D world, also while a text is still being written.

**How to use it**

1. Start the game and open the menu with **L3**. Go to **Graphics** and choose **Smooth** in the row **Letters**. It counts at once, and only for this game.
2. The 3D resolution has to be 2× or more. At 1×, there are no additional pixels for the edges. If the software renderer is set for all games, the choice also switches this game to OpenGL with 4×, as HD packs do.
3. The first texts can take a moment to change, because the app draws every letter when it first needs it.

The end of **Graphics** says how many letters on the two screens are smooth at the moment. **Original** in the same tab shows the game as the DS does.

**Which games have it**

The app looks into the file of the game for fonts, right after the start. It knows two kinds:

- **NFTR**, the format of Nintendo's own tools, which many DS games use. The font can be packed or lie in an archive.
- The format of **Animal Crossing: Wild World**, three files for each font.

If it finds none, the row says that the letters stay as they are. In the library, the row can only tell this after the game has run once. Phantom Hourglass and Animal Crossing were looked at in the simulator and on the owner's Thor, with the owner's own copies. **No other commercial game has been tested.**

**How a letter gets smooth**

1. The app reads the pictures of the letters from the file of the game, in memory. It finds out what their colors stand for: ink, the soft edge of the ink, or a shadow. A font that is not clear about it is left out.
2. A thin letter without soft edges gets a round pen. The pen goes through every pixel of the letter, and stairs become straight lines and curves. Upright and level strokes and real corners stay where they are.
3. A letter with soft edges tells more. Its shades say where the strokes ran before the letter was made for the DS. The app moves the strokes until a pen of one size would leave the same shades. This takes longer, so another thread does it beside the game.
4. In every picture, the app looks for letters on the finished 2D screens. A letter only counts if every pixel of it fits and nothing of its color touches it. Then the app takes it out, fills the place with the background and draws the smooth one there, in the same color, with the same shadow.

No game was changed for this. Nothing is written into the memory of the game, its file or its save.

**What keeps its pixels**

- Titles, buttons and signs that are pictures. The word "Menu" in Phantom Hourglass is one.
- Fonts in other formats, and letters that a game draws itself.
- Texts that the game fades or shows see-through, letters that touch each other, and letters that are cut off at the edge of the screen.
- Texts that are part of the 3D world.
- A shadow that a game makes by writing the same text twice. The letter gets smooth, and the old shadow stays behind it.
- One letter can keep its old look for one picture, for example when a text appears.

Very small and dense signs, such as % or ½ in a thin font, can look a little clumsy.

**With an HD pack.** The letters of a pack always come first. With **Smooth**, the app draws what the pack leaves out.
