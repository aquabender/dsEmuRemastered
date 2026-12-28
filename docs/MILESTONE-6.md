# Milestone 6 · One menu for everything

**Status: steps 1 to 3 are done and published as a [pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-1-debug), and the owner confirmed them on their Thor. Step 4 is done and published as [part 2](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m6-part-2-debug). The owner confirmed it on their Thor, except for one start that could not go on. The fix is published with [update 3 of Milestone 5](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-update-3-debug). It is tested in the simulator only, and there is no report from a Thor yet. Steps 5 and 6 are open.** On 2026-12-26 the owner asked for the look and the features of [this video](https://www.youtube.com/watch?v=MwtOv53ZTH8), which introduces another DS emulator. It is the guide for this milestone and the ones after it.

## What the video shows

| In the video | Twinleaf DS today | Plan |
| --- | --- | --- |
| One menu with tabs for games, states, clips, display, graphics, sound, controls, cheats, packs, assets and system | The same settings are spread over a quick menu, a profile page, Android settings and dialogs | This milestone |
| A bar on top with the icon, name, maker, region, size, revision and code of the game | Only the name | This milestone |
| Shoulder buttons switch tabs, the D-pad moves | Yes, in the quick menu | This milestone keeps it |
| Settings change while the game is visible | Done. They applied after Save & play before | This milestone |
| Save slots with pictures, named states, a state saved on exit | Slots with pictures, and a game goes on where it was left. States have no names | This milestone, names are open |
| Games as cards with region, size and maker | A plain list and a detail panel | This milestone |
| One or both screens, stacked or side by side, gap, rotation, large top screen on a stick click | Both panels of the Thor, R3 swaps the pictures. Other devices use the layout editor | Later part of this milestone |
| Left stick as stylus, right stick aims, a trigger presses | Yes | Moves into the Controls tab |
| 16:9 | Yes, by patches and with Wide 3D | Moves into the Display tab |
| Sharper textures with filters that follow edges | Only HD packs | Milestone 7 |
| Ambient occlusion, rim light, sun shadows | No | Milestone 7, shadows last |
| Assets: look at the textures of a game | No | Milestone 8, with export for HD packs |
| Wider or stronger perspective | Only wider to the sides | Milestone 9 |
| Smoother models | No | Milestone 9 |
| Clips: record inputs, replay, move the camera, export | No | Milestone 10 |
| Twice as many frames by interpolation | No | Milestone 11 |
| Redrawn letters | Yes, in HD packs | A tool that redraws them by itself, with Milestone 8 |
| Solid models instead of flat pictures, better item icons, two cameras joined to one view, stars on the lower screen | No | Needs work for every single game. After the general features |

The order can change if the owner wants something sooner.

## Rules

- Everything is our own code and our own drawings. The name, logo, font, pictures and game art of the video are not used. Its source code is not public, so nothing comes from there.
- A tab, switch or slider appears only when its function works. There are no empty tabs for later.
- Everything in the menu works with touch and with the pad.
- On two panels the menu is on the lower one, and the game stays visible on the upper one. On one panel the menu covers the game.
- Settings apply at once. The paused game draws a few more frames, about a tenth of a second, so that the change is visible.
- What cannot be undone asks first. No button moves or grows for that, so a quick second press does not hit another one.
- Original stays one press away, and it never changes the saved profile.
- Old profiles, save states and settings stay valid.

## Look

- Light: white cards on silver, one blue for everything that is active, dark blue text, gray notes. Dark: the same on black for OLED panels.
- Bar on top: game icon in a rounded frame, name in large blue italics, maker, small gray labels for region, size and revision, code and maker number, and a close button. A row of small round holes under it, like the speaker of a DS.
- Tabs with icon and name. The open tab is joined to the page. If there is no room, only the open tab shows its name.
- A page is a list of rows: name and gray note on the left, control on the right. Controls are a pill with choices, a switch, a slider or a button. A blue ring shows where the pad is.
- It has to fit from 400 dp width (lower panel of the Thor) to a 16:9 panel.

## Tabs

| Tab | Content |
| --- | --- |
| Games | The running game and the last played ones as cards. Resume, Reset, Stop |
| States | Quick slot and slots 1 to 8 with picture, date, Save, Load and Delete. Rewind. The place where the game was left |
| Display | Which LCD is on the upper panel, widescreen, whole pixels, panel sizes, assignment of the panels |
| Graphics | Original or enhanced, 3D resolution, one filter per LCD, speed and renderer. Milestone 7 adds lighting and textures |
| Sound | On or off, volume, interpolation, delay, microphone |
| Controls | Sticks, stylus, circle and dead zone, stylus pad, button mapping |
| Cheats | The cheats of this game with switches |
| Packs | HD packs of this game, import, remove |
| System | Fast forward, continue where you left off, rewind, counter, achievements, dark look, all settings |

## Steps

1. **Parts: done.** Colors, icons, bar, tabs, rows and controls, with pad and touch.
2. **Menu in the game: done.** All tabs above. It replaces the quick menu.
3. **Changes at once: done.** A paused game draws a few frames after a change.
4. **State on exit: done.** A game goes on [where it was left](#continue-where-you-left-off). If its save file is another one now, the app asks.
5. **Library.** Game cards and the same tabs for a game that is not running. The profile page goes away.
6. **One panel.** Screen layouts and the menu over the game.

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

What step 5 is meant to be. The [test report](TESTS.md) says what of it works.

- **Cards.** Every game is a card like those in the Games tab: icon, series, name, region, size, maker and Play. A on the pad plays the game. So does a finger on Play. A finger anywhere else on the card chooses the game.
- **The same tabs.** Game, States, Display, Graphics, Sound, Controls, Cheats, Packs and System, built from the same code as in a running game. With two panels they always are on the lower one and belong to the chosen card. With one panel they open over the library. L1 or R1 takes the pad into the tabs, B brings it back to the cards.
- **What is different without a running game.** There is no Original to compare with, no speed, no rewind and no Save, and the panels are assigned in a running game. A choice counts from the next start.
- **Game tab.** Play with the picture and the date of the place where the game was left, Start over, name, console, GBA slot, microphone, layout and achievements. The page behind the gear of a game only had these, so only its list of achievements stays.
- **Starting from a state.** The States tab can start a game from any of its states. It asks if the state would replace a newer save file. If a state is damaged or does not fit, the app goes back to the library. It does not start from the beginning then, because that would cost the place where the game was left. Not in hardcore mode and not in DSi mode.
- **Only once.** Start over and the chosen state count for one start. If Android ends the app and brings it back, the game goes on where it was left, as always.
- **Large games.** Settings belong to a game by the hash of its whole file. The library only reads a file when a tab needs that, and remembers the result until the file changes.
- **The profile page goes away.** Every function of it is in a tab.

## Done when

| Check | State |
| --- | --- |
| Every function of the old quick menu, profile page and display dialog is in a tab | Done for a running game. The profile page stays until step 5, for games that are not running |
| Every control works with touch and with the pad, on both panels and on one | Done in the simulator, see the [test report](TESTS.md#milestone-6-part-1--one-menu-with-tabs) |
| A changed setting is visible at once and still there after a restart | Done in the simulator |
| Nothing is cut off at 400 dp, on the simulated Thor panels and at 16:9 | Done. At 400 dp a long maker name is shortened, and pages scroll |
| Old profiles load, and the older test scenes look the same as before | Done, ten pictures are identical |
| A game goes on where it was left, however it was left, and no save is lost | Done in the simulator, see the [test report](TESTS.md#milestone-6-part-2--a-game-goes-on-where-it-was-left) |
| The owner tries it on the Thor | Steps 1 to 3: [passed](TESTS.md#thor-verification-5). Step 4: [passed except for one start](TESTS.md#thor-verification-6), and the fix is open |
