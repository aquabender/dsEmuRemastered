# Milestone 12 · A new look for the menus

**Status: the owner asked for ten questions on 2027-01-01 and answered them, and with that part 1 has its go-ahead. It comes before Milestones 9 to 11, which keep their numbers. Part 1 is [published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-1-debug) since 2027-01-02. Part 2 is [published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-2-debug) since the same day, and so is its [update 1](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-2-update-1-debug): in the dark look you see more of the game behind the menus, and the library does not freeze after sleep any more. All of it was tested in the simulator only, and the owner's report from the Thor is open.**

## The owner's answers

| Question | Answer |
| --- | --- |
| Which look? | Two, chosen from pictures. **Soft** is the light look: calm, rounder than now, with the color of the game's icon at the top. **Glass** is the dark look: see-through cards over a blurred picture of the game, and the game's color for what is chosen. The switch in **System** changes between them |
| How does the library use both screens? | Like a 3DS. The games are on the lower touch screen, and the upper one shows the chosen game big. L1 or R1 opens its settings |
| What does the tile of a game show? | The last scene, from where it was left, with the small icon on it. A game that was never played shows its icon |
| How are the ten tabs arranged? | As now, all ten beside each other |
| What comes first in the menu of a game? | A quick page in the **Games** tab: resume, quick save, quick load, and the settings that the player has pinned there |
| How do save states look? | Two big pictures in a row, and a state can have a name |
| Which letters? | Rounder ones, from the free font [Nunito](https://github.com/google/fonts/tree/main/ofl/nunito) (open license). The owner chose them from a picture with both kinds |
| What is there while a game starts? | A short loading screen on both screens with the icon, name and color of the game |
| Movement and sounds? | Both. The sounds are soft clicks, made for this project, and the **Sound** tab can switch them off |
| In which order? | The library first. Each part is its own release, and each release needs its own yes |

## Parts

| Part | What it brings | State |
| --- | --- | --- |
| 1 | [The new look](#the-two-looks) on every page, and [the library like a 3DS](#the-library) | [Published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-1-debug), waits for the owner's report |
| 2 | [The quick page](#the-quick-page), and [save states with big pictures and names](#save-states) | [Published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-2-debug), waits for the owner's report |
| 3 | Loading screen, movement and sounds | Planned |

## Rules

- The rules of [Milestone 6](MILESTONE-6.md#rules) stay: our own code and drawings, everything works with touch and with the pad, and what cannot be undone asks first.
- All functions stay. Nothing that the menus can do today gets lost or harder to reach.
- The picture of a last scene stays on the device. It is made when the player leaves the game, in the resolution in which the game was drawn.
- Texts have enough contrast in both looks, whatever color a game has.
- On one panel, the library shows the tiles alone, and the tabs of a game open over them.
- The menus never make a game slower, and a game never waits for an animation.

## The two looks

- **Soft** is the light one. The top of a page has the color of the game and fades into a quiet white. Every setting is a white card with a soft shadow. What is chosen is blue.
- **Glass** is the dark one. Every page lies over a blurred, darkened picture of the game, and the cards are see-through. What is chosen has the color of the game.
- **The color of a game** is the strongest one of its icon. An icon that is only gray, black or white gives none, and then the app's own blue is there. Light colors get dark letters and the other way round. A test goes through 125 colors and makes sure that every text has enough contrast.
- **The picture behind Glass** is what the game shows when the menu opens, or its last scene in the library. It is as soft as in the sketch that the owner chose, so one still recognizes the place. It gets only as dark as the small gray text needs it, and its brightest places lose more light than the rest. Part 2 still blurred it about five times as much, and only clouds of color were left.
- **Letters:** Nunito in four weights, from one file in the app. Android 7 has no way to choose a weight from it and keeps its own letters there.
- The thick line shows where the pad is, as before. It is blue in the light look and white in the dark one.
- The switch is **System → Dark look**, and in the library also **Settings → Dark look**. It counts at once.

## The quick page

It is the top of the **Games** tab in a running game. The tab is the first one, so **L3** leads straight to it.

- **Three large buttons:** Resume, Quick save and Quick load. They have their places from the first moment on, also while the app still looks for the states. Otherwise somebody who is quick could save over the state that they want to load.
- **Quick save** replaces the last quick state without a question, as its button on the pad always did. The menu stays open, and the button says **Saved** or **Not saved**.
- **Quick load** has the picture of the state and says how old it is. It is off without a state and in hardcore mode.
- **Pinned settings** are the same rows as in their own tabs, built by the same code. All settings of Display, Graphics, Sound, Controls and System can be pinned. Cheats, packs and textures belong to one game, so they cannot.
- **X** on a setting pins it or takes it away, and so does a finger that stays on it. The line at the bottom says what happened. At first, **Picture** and **Volume** are pinned.
- The card of the running game is gone, because the top of the menu already has its icon, name and cartridge. The other games that were played last are below the settings.

## Save states

- **Two in a row** on a Thor, and more on a wider panel. The picture is the last thing that the game showed, like the last scene in the library: the screen with more in it, up to 1280 pixels wide.
- **The newest state comes first.** A new one shows up right beside the button that made it. The place where the game was left comes last, because the app fills it by itself.
- **New state** is always the first card. It takes the first free one of the eight places. When all are in use, a line says so.
- **Names:** the pencil asks for one on the panel with the keyboard, in the look of the menu. The quick state and the place where the game was left have names from the app.
- A name stays when another state is saved in its place, and goes when the state is deleted. Names and sharp pictures are only on this device. The files of the states are the same as before, so older builds can read them.
- **The pad goes along** with a state that moves to another place after it was saved.

## The library

- **Two panels:** the games are on the lower one, three in a row on a Thor. The upper one shows the last scene of the chosen game over the whole panel, its name, when it was played, and what the keys do.
- **One panel:** the games alone. A line at the bottom has the name of the chosen one and when it was played. It can be any size from 400 dp on, also upright.
- **The pad:** the cross or the left stick chooses, also right after a finger. A plays the game where it was left. X starts it over: the first press only asks, and the second one within five seconds does it. L1 or R1 opens the tabs of the game. Up from the first row leads to the buttons for all games.
- **Touch:** a tap chooses, and a tap on the chosen game plays it. A finger that stays on a tile opens its tabs. **Continue** and **Game settings** are at the bottom.
- **The last scene:** when a game is left, the app copies the picture of one of the two screens, the one with more in it. The copy is as sharp as the game was drawn, with its textures, light and wide sides, up to 1280 pixels wide. It stays in the app's own folder, one picture per game. A game that was played before this build shows the picture of its newest state instead, and one without any picture shows its icon.
- **Search:** the question for a name is on the upper panel, and the games follow while you write. **Show all** or B brings all of them back.
- **The page for all games** is behind **Settings**: the settings of the app, the order, the dark look, a search for new games, the menu of the DS or DSi, and DSiWare. Before, these were at the top right of the library.
- The tabs of a game, starting from a state and everything else are as [Milestone 6](MILESTONE-6.md#library) has made them.
