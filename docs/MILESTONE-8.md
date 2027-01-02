# Milestone 8 · Smooth letters and a tab for textures

**Status: the owner answered five questions on 2026-12-29, and with that the milestone has its go-ahead. Part 1 is [published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-1-debug) since 2026-12-30. It was tested in the simulator and with five games on the owner's Thor, there in the [test app](DEVICE-TESTS.md). [Update 1](#update-1--thinner-letters) is [published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-1-update-1-debug) since the same day and makes the letters less bold. The owner's report from normal play is still open. Part 2, the [Textures tab](#textures-tab), is [published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-2-debug) since 2026-12-31. It was tested in the simulator, and the owner's report from the Thor is open. Part 3, [Remastered and Re-Game](#remastered-and-re-game), was ordered on 2027-01-02 and is [published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-3-debug) since the same day. It was tested in the simulator, and the owner's report from the Thor is open.**

## What it adds

| Part | What you see | State |
| --- | --- | --- |
| 1. [Smooth letters](#smooth-letters) | The texts of a game get clean, round edges, without an HD pack | [Published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-1-update-1-debug) with update 1, waits for the owner's report |
| 2. [Textures tab](#textures-tab) | All 3D textures that a game has shown, and an export as the start of your own HD pack | [Published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-2-debug), waits for the owner's report |
| 3. [Remastered and Re-Game](#remastered-and-re-game) | Two more looks for the letters, with an alphabet that was drawn for this app | [Published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m8-part-3-debug), waits for the owner's report |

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
- The method and the code are our own. **Smooth** uses the typeface that the device already has. **Remastered** and **Re-Game** use letters that we drew ourselves, and the app has no font file of somebody else. No letters or textures of a game go into this repository, a release or a test report.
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

**With an HD pack.** The letters of a pack always come first. With **Smooth**, **Remastered** and **Re-Game**, the app draws what the pack leaves out.

### Remastered and Re-Game

![One text with Original, Smooth, Remastered and Re-Game](avd/letter-looks.jpg)

On 2027-01-02 the owner got a showcase of letters in the style of two pictures they had sent. They liked it and asked for it in the app. These answers came before the work:

| Question | Answer |
| --- | --- |
| How thick should the letters be? | Two choices. **Remastered** is as thick as the showcase, and **Re-Game** is as thick as the letters of each game |
| What happens to their shape? | They keep it. All letters of a text have one size and stand where the game puts its letters |
| Which signs? | Letters and digits, accents such as é, ü, ñ and ß, and many signs |
| For which games? | The owner chooses it per game. It is off at first |
| When? | After the clearer glass, as its own release |

**How to use it.** Start the game, open the menu with **L3**, go to **Graphics** and choose **Remastered** or **Re-Game** in the row **Letters**. It counts at once, and only for this game. Like **Smooth**, both need a 3D resolution of 2× or more.

**How it works**

1. [alphabet.py](../tools/letters/alphabet.py) draws the alphabet from curves, 123 signs in all. The app puts letters with an accent together from two of them. It is our own drawing. Some letters of the showcase were traced from the owner's pictures, where they come from somebody else's font. None of them is in the app or in this repository. Each letter was drawn anew in the same style.
2. The letters of a font in the game say on which line they stand, how high capital and small letters are, and how wide the font runs. Every letter of the alphabet gets this size, so a text looks even.
3. A letter stands in the middle of the place where the ink of the game's letter is. It can be at most half a pixel of the DS wider than that, so there is still space between two letters. Dots stay round, also where the game leaves them little room.
4. **Remastered** keeps the strokes as they are drawn. **Re-Game** makes them thinner or thicker until a text has as much ink as with **Smooth**, which follows each font of the game. The app knows how thick each letter is drawn, so all letters of a text weigh the same.
5. Signs that the alphabet does not have, such as Japanese, look the same as with **Smooth**. So do letters that the app is not sure about.

Finding letters on the screens, the colors and everything that keeps its pixels are the same as with [Smooth letters](#smooth-letters).

## Textures tab

![The Textures tab beside the picture of a test scene](avd/textures-tab.jpg)

An HD pack needs a picture for every texture it replaces, and until now nobody could get these pictures from the app. **Textures** is a new tab in the menu of a running game. It shows every texture that the 3D scene has used since the start of the game. One button saves all of them as an HD pack that works at once, so you only paint over what you want to change.

**How to use it**

1. The graphics chip has to draw the 3D scene. For that, choose **Enhanced** and a 3D resolution under **Graphics**. If this is missing, the tab says so.
2. Play. What you see in 3D comes into the list by itself, also while the menu is closed.
3. Open the menu with **L3** and go to **Textures**. What is on the screens now comes first. Choose a picture to see it large, once as the game has it and once four times as large. Below are its size, its kind of colors and its name in a pack.
4. **Save file** asks for a place and writes a zip. That goes on when you close the menu. **Cancel** ends it and removes the unfinished file.
5. Import the zip under **Packs** to see it in the game. The [pack guide](packs/README.md#start-from-the-textures-of-a-game) says how to make your own pack from it.

**What the zip holds**

| Place | Content |
| --- | --- |
| `textures` | Every texture four times as large. The filter behind **Graphics → Textures** draws them: Smooth if this game uses Smooth, and Sharp otherwise |
| `originals` | The same textures as the game has them. The app ignores this folder |
| `pack.json` | Which image belongs to which texture |
| `READ-ME.txt` | How to go on, in short |

**How it works**

Every third picture, the app looks through the polygons that the 3D scene is made of, and finds the texture of each one in the video memory of the DS. A new one is copied into a list, with the colors it uses. The app only reads there. Nothing in the memory of the game, its file or its save changes.

A place in the memory that gets one new picture after the other shows a film or something like it. There, a picture only counts if three looks have seen it. So a film adds a few pictures to the list and not thousands.

**What to expect**

- It works with every game that has 3D graphics, because it reads the memory of the DS and knows nothing about single games. Five commercial games were looked at, with the owner's own copies in the simulator. **No other one has been tested.**
- The backgrounds and figures of the 2D screens are not in the list. A game without 3D has no textures at all.
- The list starts empty with every start of the game, and it only has what you have seen. For a pack of a whole place, walk through all of it first.
- Some games draw texts and figures as small flat pieces in 3D. Professor Layton is one of them. These pieces are in the list too.
- If the colors of a texture change, it is in the list once for every set of colors.
- A pack also replaces pictures that **Graphics → Textures** leaves alone, for example flat ones that are shown in exactly their own size. The figures in Professor Layton are such pictures, and they get smooth with a pack.
- The list has room for 16,384 textures or 64 MB. A pack has room for 512 MB. If a game has more, the app saves as many as fit, those on the screens first, and says how many these are.
- The pictures belong to the makers of the game. Only share what you have drawn yourself.
