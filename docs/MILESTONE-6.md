# Milestone 6 · One menu for everything

**Status: steps 1 to 3 are done and published as a [pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-1-debug), and the owner confirmed them on their Thor. Step 4 is done and published as [part 2](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-2-debug). The owner confirmed it on their Thor, except for one start that could not go on. The fix is published with [update 3 of Milestone 5](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-update-3-debug). Step 5, the library, is done and published as [part 3](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-3-debug). The owner confirmed both on their Thor on 2026-12-28. Step 6, [one panel](#one-panel), is done and published as [part 4](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-4-debug). On their Thor, the owner found a crash when they went from one panel back to both. [A fix](#back-to-both-panels) is published as [update 1](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-4-update-1-debug), and the owner confirmed on 2026-12-29 that the crash is gone. [Update 2](TESTS.md#milestone-6-part-4-update-2--the-wait-behind-the-crash) also ends the wait behind it. It is [published](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-4-update-2-debug), and the owner confirmed it on their Thor the same day. With that, Milestone 6 is complete.** On 2026-12-26 the owner asked for the look and the features of [this video](https://www.youtube.com/watch?v=MwtOv53ZTH8), which introduces another DS emulator. It is the guide for this milestone and the ones after it.

## What the video shows

| In the video | Twinleaf DS | Plan |
| --- | --- | --- |
| One menu with tabs for games, states, clips, display, graphics, sound, controls, cheats, packs, assets and system | Done, in a running game and in the library. They were spread over a quick menu, a profile page and dialogs | This milestone, without clips and assets |
| A bar on top with the icon, name, maker, region, size, revision and code of the game | Done | This milestone |
| Shoulder buttons switch tabs, the D-pad moves | Done | This milestone |
| Settings change while the game is visible | Done. They applied after Save & play before | This milestone |
| Save slots with pictures, named states, a state saved on exit | Slots with pictures, and a game goes on where it was left. States have no names | This milestone. Names come with [Milestone 12](MILESTONE-12.md) |
| Games as cards with region, size and maker | Done | This milestone |
| One or both screens, stacked or side by side, gap, rotation, large top screen on a stick click | Done for one panel. On both panels of the Thor, R3 swaps the pictures. Other devices use the layout editor | This milestone |
| Left stick as stylus, right stick aims, a trigger presses | Yes, in the Controls tab | This milestone |
| 16:9 | Yes, by patches and with Wide 3D, in the Display tab | This milestone |
| Sharper textures with filters that follow edges | Done, in the Graphics tab | [Milestone 7](MILESTONE-7.md) |
| Ambient occlusion, rim light, sun shadows | Done, in the Graphics tab | [Milestone 7](MILESTONE-7.md) |
| Assets: look at the textures of a game | Done, in the Textures tab, with export for HD packs | [Milestone 8](MILESTONE-8.md#textures-tab) |
| Wider or stronger perspective | Only wider to the sides | Milestone 9 |
| Smoother models | No | Milestone 9 |
| Clips: record inputs, replay, move the camera, export | No | Milestone 10 |
| Twice as many frames by interpolation | No | Milestone 11 |
| Redrawn letters | Yes, in HD packs | [Milestone 8](MILESTONE-8.md) redraws them by itself |
| Solid models instead of flat pictures, better item icons, two cameras joined to one view, stars on the lower screen | No | Needs work for every single game. After the general features |

The order can change if the owner wants something sooner.

## Rules

- Everything is our own code and our own drawings. The name, logo, font, pictures, game art and code of the emulator in the video are not used.
- A tab, switch or slider appears only when its function works. There are no empty tabs for later.
- Everything in the menu works with touch and with the pad.
- On two panels the menu is on the lower one, and the game stays visible on the upper one. On one panel both share it.
- Settings apply at once. The paused game draws a few more frames, about a tenth of a second, so that the change is visible.
- What cannot be undone asks first. No button moves or grows for that, so a quick second press does not hit another one.
- Original stays one press away, and it never changes the saved profile.
- Old profiles, save states and settings stay valid.

## Look

[Milestone 12](MILESTONE-12.md#the-two-looks) has given the menus a new look since. What stays of this one:

- Tabs with icon and name. If there is no room, only the open tab shows its name.
- A page is a list of rows: name and gray note on the left, control on the right. Controls are a pill with choices, a switch, a slider or a button. A blue ring shows where the pad is.
- It has to fit from 400 dp width (lower panel of the Thor) to a 16:9 panel.

## Tabs

| Tab | Content |
| --- | --- |
| Games | The running game and the last played ones as cards. Resume, Reset, Stop. [Milestone 12](MILESTONE-12.md#the-quick-page) makes a quick page of it |
| States | Quick slot and slots 1 to 8 with picture, date, Save, Load and Delete. Rewind. The place where the game was left. [Milestone 12](MILESTONE-12.md#save-states) adds names and bigger pictures |
| Display | Which LCD is on the upper panel, how both share one panel, widescreen, whole pixels, panel sizes, assignment of the panels |
| Graphics | Original or enhanced, 3D resolution, one filter per LCD, speed and renderer. [Milestone 7](MILESTONE-7.md) adds textures and light |
| Sound | On or off, volume, interpolation, delay, microphone |
| Controls | Sticks, stylus, circle and dead zone, stylus pad, button mapping |
| Cheats | The cheats of this game with switches |
| Packs | HD packs of this game, import, remove |
| System | Fast forward, continue where you left off, rewind, counter, achievements, dark look, all settings. After a crash or a problem with a panel also what went wrong |

## Steps

1. **Parts: done.** Colors, icons, bar, tabs, rows and controls, with pad and touch.
2. **Menu in the game: done.** All tabs above. It replaces the quick menu.
3. **Changes at once: done.** A paused game draws a few frames after a change.
4. **State on exit: done.** A game goes on [where it was left](#continue-where-you-left-off). If its save file is another one now, the app asks.
5. **Library: done.** [Game cards](#library), and the same tabs for a game that is not running. The profile page is gone.
6. **One panel: done.** [Screen layouts](#one-panel), and the menu beside the game.

## Continue where you left off

- **What it is.** A save state of its own with a picture, `<game>.ml9` beside the other states.
- **When it is saved.** When a game is stopped, and whenever the app leaves the screen: Home, sleep, another app or another game. After that Android can end the app at any time.
- **Swiping the app away.** Android ends the app about a tenth of a second later, which is too soon. `SavingReceiver` keeps it alive until everything is saved. It needs no permission and no notification.
- **If the app is ended while it saves.** The new state first goes to the app's own storage, which is fast, and replaces the old one there only when it is complete. From there it is copied to the folder of the states, which can be slow or full. The game closes without waiting for that. Until the state has arrived, the copy in the app's own storage counts. So there is always one whole state, the new one or the one before.
- **The save file.** By itself the emulator core writes it one or two seconds after the game has saved. Now it is also written as soon as the app leaves the screen, before the state. The two always agree then.
- **At the next start.** The app checks that the state is complete, has the right format and belongs to this ROM and this GBA slot. If not, the game starts from the beginning, and a short message says so.
- **Another save file.** A state brings its own copy of the save memory along, and loading it replaces the save file. If the two differ, the app asks which one to use. It compares the content and not the date, so a copied or restored file is only a reason to ask if it has something else in it.
- **After a crash.** If the app crashes within three seconds after going on, the state can be the reason. So the next start asks whether to try it again or to start over, and nobody is locked out of a game. From Android 11 on the system tells the app how it ended the last time. Swiping it away or Android's own cleaning up is no crash, and the game simply goes on. Older versions cannot tell the difference, so there the app asks in both cases.
- **A game that switches the DS off** starts from the beginning the next time.
- **Not in hardcore mode,** which allows no states. **Not in DSi mode,** because a state does not hold the internal storage of a DSi.

## Library

[Milestone 12](MILESTONE-12.md#the-library) has put tiles in the place of the cards, and the games on the lower panel. The tabs are still the same. The [test report](TESTS.md#milestone-6-part-3--the-library) says how this first version was tested.

- **Cards.** Every game is a card like those in the Games tab: icon, series, name, region, size, maker and Play. A on the pad plays the game. So does a finger on Play. A finger anywhere else on the card chooses the game.
- **The pad always comes back to the chosen card,** from the tabs, from a game and from the buttons at the top.
- **Search and order.** The search looks at the shown name, the name on the cartridge and the file name, and "Cafe" also finds "Café". The games are in the order of their names or of the last time they were played, and the same choice again turns the order around. A new order begins at its first card. Games that were never played stay together, by name.
- **The same tabs.** Game, States, Display, Graphics, Sound, Controls, Cheats, Packs and System, built from the same code as in a running game. With two panels they always are on the lower one and belong to the chosen card. With one panel they open over the library. L1 or R1 takes the pad into the tabs, B brings it back to the cards.
- **What is different without a running game.** There is no Original to compare with, no speed, no rewind and no Save, and the panels are assigned in a running game. A choice counts from the next start.
- **Game tab.** Play with the picture and the date of the place where the game was left, Start over, name, console, GBA slot, microphone and achievements. Without the Thor panels it also has the layout. The page behind the gear of a game only had these, so only its list of achievements stays.
- **Starting from a state.** The States tab can start a game from any of its states. It asks if the state would replace a newer save file. If a state is damaged or does not fit, the app goes back to the library. It does not start from the beginning then, because that would cost the place where the game was left. Not in hardcore mode and not in DSi mode.
- **Only once.** Start over and the chosen state count for one start. If Android ends the app and brings it back, the game goes on where it was left, as always.
- **Large games.** Settings belong to a game by the hash of its whole file. The library only reads a file when the pad or a finger gets to its tabs. It remembers the result as long as the app runs and the file stays the same.
- **Android can end the app while another screen is open,** such as the file picker for a pack. What comes back from there still reaches the right game.
- **The profile page is gone.** Every function of it is in a tab.

## One panel

The [test report](TESTS.md#milestone-6-part-4--one-panel) says how it was tested.

With one panel both DS screens share it. That is the case if **Display → Panels** is on One, or if the other panel is off or not there. A device that never had a second display keeps the layout editor of melonDS and its buttons on the screen. It only gets the menu beside the game.

**Screen layouts, in the Display tab**

| Setting | Choices | Counts for |
| --- | --- | --- |
| Screens | One large, Stacked, Side by side | All games |
| Large screen | Top screen, Touch screen. R3 swaps it for a moment | This game |
| Small screen | Off, S, M, L. It is a quarter, a third or half as wide as the large one | All games |
| Corner | ↖ ↗ ↙ ↘ of the panel, also if the screens are turned | All games |
| Upper, right, lower or left screen | Top screen, Touch screen, if both have the same size. It is the same choice as Upper screen with two panels | This game |
| Gap | 0 to 96 DS pixels between two screens of the same size. A DS has about 90 | All games |
| Turn | 0°, 90°, 180°, 270° clockwise, for games that are held like a book | This game |

- Stacked without a gap stays the default, and it looks exactly as before.
- The large screen moves away from the small one as far as it can. With widescreen it stays in the middle, because it shows more on both sides.
- A finger on a small top screen reaches the touch screen below it. The small screen is only a picture then.
- Turn works like turning the whole DS. Touches, the cross and the sticks for the stylus turn with the pictures, so a press to the left still goes to the left on the panel.

**The menu and the game share the panel**

- The menu takes one half, and the whole picture of the panel is beside it, or above it on an upright panel. So every change is visible at once, as with two panels.
- Hold **Y** or a finger on the picture to see it in full size without the menu.
- The menu gets at least 400 dp beside the picture or 360 dp below it, and the picture at least 200 dp. If the panel is too small for both, the menu covers the game as before.
- Reset and Stop are right below the card of the running game, above the other games.

**Limits**

- Wide 3D needs room on both sides of a screen, so a screen that fills the whole width of the panel gets smaller. The small screen in the corner has no such room. The menu says so then: "Wide 3D needs the large screen. R3 swaps the pictures".
- For games that are held like a book, **Stacked** with 270° puts the top screen on the left and the touch screen on the right. If you set such a game to left-handed, it needs 90°. No game of this kind has been tried here. **Side by side** with 90° or 270° puts one above the other, and that is small on a wide panel.

### Back to both panels

In part 4, the owner's game crashed when they switched **Display → Panels** from One back to Both. Update 1 fixes that, and the owner confirmed it on their Thor. What **Last crash** said there showed [the cause](TESTS.md#the-cause): the app hung. The thread that draws was waiting for the next picture of a game that the menu had paused, with a time limit from Android that practically never came, and the menu was waiting for that thread.

- **Every window has one owner.** Android can take the window of a panel away at any time. One thread draws on all panels, and now it leaves a window before Android takes it. Before, it kept the last one until it drew on another.
- **The menu does not wait forever.** It waits up to two seconds for that thread and then goes on. Before, there was no limit, and Android ends an app that does not answer.
- **An error on one panel is not the end.** The app tries that panel again after a moment. If the second panel cannot be used at all, both screens go to the first one. **System → Last problem** says what went wrong.
- **System → Last crash** is there after a crash of the past seven days. It says when and why the app ended and where in the code. **Share** gives the text to another app of your choice. The app sends nothing by itself. On Android 11 and later that covers all kinds of crashes, before that only errors in the app's own code.
- **The wait itself has an end** since [update 2](TESTS.md#milestone-6-part-4-update-2--the-wait-behind-the-crash). Whatever Android says, the thread that draws waits for two pictures of a DS at most, about 0.03 seconds. Before, the picture behind the menu could stand still until the game went on, and going from both panels to one could take two seconds.
- **Stop waits for the picture that is being drawn.** That picture belongs to the emulator, so the emulator is only freed after it. Before, **Stop** could crash the app during such a wait if **Continue where you left off** was switched off.

## Done when

| Check | State |
| --- | --- |
| Every function of the old quick menu, profile page and display dialog is in a tab | Done, for running games and for the others |
| Every control works with touch and with the pad, on both panels and on one | Done in the simulator, see the test reports for [the menu](TESTS.md#milestone-6-part-1--one-menu-with-tabs), [the library](TESTS.md#milestone-6-part-3--the-library) and [one panel](TESTS.md#milestone-6-part-4--one-panel) with [its fix](TESTS.md#milestone-6-part-4-update-1--from-one-panel-back-to-both) |
| A changed setting is visible at once and still there after a restart | Done in the simulator. The owner confirmed on their Thor that a change shows at once |
| Nothing is cut off at 400 dp, on the simulated Thor panels and at 16:9 | Done. At 400 dp a long maker name is shortened, and pages scroll |
| Old profiles load, and the older test scenes look the same as before | Done. The pictures of the test scenes are identical, pixel by pixel |
| A game goes on where it was left, however it was left, and no save is lost | Done in the simulator, see the [test report](TESTS.md#milestone-6-part-2--a-game-goes-on-where-it-was-left) |
| The owner tries it on the Thor | Steps 1 to 3: [passed](TESTS.md#thor-verification-5). Step 4: [passed except for one start](TESTS.md#thor-verification-6), and the fix [passed](TESTS.md#thor-verification-8). Step 5: [passed](TESTS.md#thor-verification-9). Step 6: [a crash](TESTS.md#thor-verification-10), and the fix [passed](TESTS.md#thor-verification-11). The end of the wait behind it [passed](TESTS.md#thor-verification-12) too |
