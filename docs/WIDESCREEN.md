# Widescreen

Twinleaf DS can show more of a game's 3D world on the left and right of a 16:9 screen. Round things stay round, and your game file never changes. There are two ways to get there, and a game uses one of them at a time.

| | Wide 3D | 16:10 and 16:9 |
| --- | --- | --- |
| Works with | Every game with a 3D world | 110 games, see [the list](#games-at-1610-and-169) |
| What draws the sides | The app | The game itself, with a patch for its exact version |
| Health bars, maps and text | Keep their shape and stay in the middle | Are stretched with the picture |
| 3D world on the touch LCD | Gets wider too | Stays 4:3 |
| What can go wrong | Things are missing at the sides if the game leaves them out, see [below](#games-that-leave-things-out) | Things appear late at the edges |
| Renderer | OpenGL | OpenGL or software |

**Which one?** Try Wide 3D first. If things are missing at the sides and your game is on the list, try 16:9.

**What has been tested.** Every commercial game counts as unverified in this app until someone reports a result from a real device.

| Game | Result |
| --- | --- |
| The Legend of Zelda: Phantom Hourglass (USA), Wide 3D | The first version had wrong sides on land. The owner of this project reported it from a Thor. [Update 1](MILESTONE-5.md#update-1) fixes the faults that showed up in the simulator between the start of the game and the mountain cave. The owner has confirmed the fixes on a Thor, on land. Trees and bushes still vanished at some places, because the game leaves them out. [Update 3](MILESTONE-5.md#update-3) makes the game send them. It is tested in the simulator only. The Temple of the Ocean King, other islands and the sea have not been reported |
| Animal Crossing: Wild World (USA, Rev 1), Wide 3D | Tested in the simulator with the owner's own copy: the town at night and by day, the beach, the town hall, the museum, two shops and the player's house. Four faults showed up, and [update 2](MILESTONE-5.md#update-2) fixes them. The owner of this project had a [list of checks](TESTS.md#thor-verification-7) for a Thor and reported no fault with this game |
| All others | Not tested |

The patches come from [TWiLight Menu++](https://github.com/DS-Homebrew/TWiLightMenu), where their authors made them for the 16:10 screen of the 3DS. The project's own scenes for both ways are Prism Isle and Prism Road.

![Prism Isle at 4:3 and with Wide 3D](avd/isle-compare.jpg)

## Turn it on

1. Start the game and open the menu with L3 or Back.
2. Go to **Display** and choose a value for **Widescreen**: Off, 16:10, 16:9 or Wide 3D. A game without a patch has only Off and Wide 3D. The change is visible at once.

In builds up to Milestone 5, Widescreen is under **Graphics**, and **Save & play** applies it.

The choice belongs to the game, so you can also make it in the library, in the same tab. **Original** in the Graphics tab always brings back the untouched 4:3 picture.

The line under Widescreen says what is happening:

| Text | Meaning |
| --- | --- |
| Wide 3D | The app is drawing the sides |
| Wide 3D is ready. This scene is 4:3 | This menu, video or 2D scene has nothing to show at the sides |
| Wide 3D needs the upper screen. R3 swaps the pictures | The 3D world is on the lower panel, which has no room for sides |
| Wide 3D needs the large screen. R3 swaps the pictures | The 3D world is on the small screen in the corner of [one panel](MILESTONE-6.md#one-panel) |
| Wide 3D has no room beside the picture | The picture fills the whole width of the display |
| Wide 3D needs OpenGL | The device or the driver cannot draw it |
| Widescreen 16:9 or 16:10 | The game is drawing a wide picture |
| Widescreen is ready. This scene is 4:3 | The patch is active, but this menu or scene is not drawn wide |
| Widescreen is waiting for the game | The part of the game with the camera is not loaded yet, or this copy was changed |
| Widescreen is off in hardcore mode | RetroAchievements hardcore mode does not allow either way |

## Games with their 3D world on the touch screen

The Legend of Zelda: Phantom Hourglass and Spirit Tracks are played on the touch LCD. The Thor's lower panel is almost square, so there is no room beside that picture.

- Press **R3** to bring the touch LCD to the upper panel. To start that way every time, choose **Display → Upper screen → Touch screen** for this game.
- If both screens share [one panel](MILESTONE-6.md#one-panel), stacked and side by side leave room at the sides of both, so there is nothing to swap. With one large screen, choose **Large screen → Touch screen**.
- Tap and draw in the middle of the upper screen, where the DS picture is. The game does not know about the sides, so nothing there can be tapped. A touch that starts there acts at the edge of the DS picture.

## What to expect from Wide 3D

- The middle is the picture that the game asked for. It gets 43 more DS pixels on each side, which makes 342×192 or 16:9.
- A game decides what it sends to the screen. If it leaves out what a DS would not show, things are missing at the sides or appear late there. How often this happens depends on the game. For some games the app knows how to prevent it, see [below](#games-that-leave-things-out).
- Film scenes that are made of 3D get wider like the rest of the game. Menus, videos and 2D scenes stay 4:3 with black sides. The sides open again by themselves.
- Fades, tints and brightness go on at the sides. A background that is one flat picture goes on like in a mirror, in 2D and in 3D.
- A picture that hides the whole world, such as a page of a story, has nothing beside it, so the sides are black. When the picture closes in a circle, the circle goes on beside the LCD. In games that make it with a window of the DS, like Animal Crossing, that needs [update 2](MILESTONE-5.md#update-2).
- Hearts, text boxes, maps and buttons only exist on the LCD. They end at the border of the 4:3 picture, and one that slides in appears there. The world goes on beside them. The snowflakes and raindrops in Animal Crossing are 2D too.
- Games with 3D on both LCDs get sides on both of them. A game that only shows a stored copy of its 3D picture stays 4:3.
- Save states work with and without it, and their small pictures show the DS picture.
- The app draws a third more. If a game gets slower, choose a lower 3D resolution.

### Games that leave things out

A game that draws only what fits into 4:3 keeps the limits of its view somewhere in its memory. If they are known, the app moves them outwards while Wide 3D is on, and the game sends what stands at the sides too. You do not have to do anything for it.

| Game | Since |
| --- | --- |
| The Legend of Zelda: Phantom Hourglass (USA) | [Update 3](MILESTONE-5.md#update-3) |

This works for one exact version of a game. All other games work as before. Another game needs numbers of its own, and finding them takes a copy of that game.

## What to expect from 16:10 and 16:9

- The upper LCD changes its shape by itself. The app measures every picture and shows it as wide as the game drew it, so menus and film scenes that stay 4:3 look normal.
- Flat things on top of a wide picture, such as a lap counter or a map, are stretched with it.
- Things can appear late at the left and right edge, because some games skip what 4:3 would not show.
- The touch LCD stays 4:3, and touch works as before. If a game also shows 3D there, it can look narrow.
- Some games read the setting only when a scene starts. Then the change shows after the next door, race or menu.
- The values for 16:10 come from the authors of the patches, who made them for other hardware. The values for 16:9 are calculated from them.
- Save states contain the game's own numbers, so they also work with widescreen off. A game that sets up its camera once per scene can look narrow until its next scene. The small pictures of save states are always 4:3, so a wide scene looks narrow there.

## Games at 16:10 and 16:9

| Game | Versions with a patch |
| --- | --- |
| 007: Blood Stone | USA, Europe, Germany, France |
| American Dragon: Jake Long - Attack of the Dark Dragon | USA, Europe |
| Asphalt: Urban GT | USA, Europe, Japan |
| Asphalt: Urban GT 2 | USA, Europe |
| Assassin's Creed: Altair's Chronicles | USA, Europe |
| ATV Wild Ride | USA |
| Bakugan: Battle Brawlers | USA, Europe |
| Bakugan: Battle Trainer | USA, Europe |
| Bakugan: Defenders of the Core | USA, Europe, Japan |
| Bratz: Fashion Boutique | USA |
| Brothers in Arms DS | USA, Europe |
| Call of Duty 4: Modern Warfare | Europe, Germany, France, Italy, Spain, Japan, Korea |
| Call of Duty: Black Ops | USA, Europe, Germany, France |
| Call of Duty: Modern Warfare 3: Defiance | USA, Europe, Germany, France |
| Call of Duty: Modern Warfare: Mobilized | USA, Germany, France, Italy, Spain |
| Call of Duty: World at War | USA, Europe, Korea |
| Cars 2 | USA |
| Cartoon Network Racing | USA, Europe |
| Chibi-Robo!: Park Patrol | USA, Japan |
| Chicken Little: Ace in Action | USA, Europe, Japan |
| Cookie & Cream | USA, Europe, Japan |
| C.O.P.: The Recruit | USA, Europe |
| de Blob 2 | USA, Europe |
| Dementium II | Europe, Japan |
| Dementium: The Ward | Europe, Japan |
| Dragon Quest IX: Sentinels of the Starry Skies | USA, Europe, Japan |
| Dragon Quest Monsters: Joker | Europe, Japan |
| Dragon Quest Monsters: Joker 2 | USA, Europe, Japan |
| Dragon Quest Monsters: Joker 2: Professional | Japan |
| Drone Tactics | USA, Japan |
| Ferrari Challenge: Trofeo Pirelli | USA, Europe |
| FIFA Street 2 | USA, Europe |
| Final Fantasy Crystal Chronicles: Echoes of Time | USA, Europe, Japan |
| Final Fantasy Crystal Chronicles: Ring of Fates | USA, Europe, Japan |
| Final Fantasy IV | Europe, Japan |
| Final Fantasy: The 4 Heroes of Light | USA, Europe, Japan |
| G.I. Joe: The Rise of Cobra | USA, Europe |
| GoldenEye 007 | USA, Europe, Canada, Germany, France, Italy, Spain |
| Grand Theft Auto: Chinatown Wars | USA, Japan |
| Herbie: Rescue Rally | USA, Europe |
| Jet Impulse | Japan |
| Juiced 2: Hot Import Nights | USA, Europe |
| Kim Possible: Global Gemini | USA, Europe |
| Kingdom Hearts: 358-2 Days | USA, Europe, Japan |
| Kingdom Hearts: Re-coded | USA, Europe, Japan |
| Lara Croft Tomb Raider: Legend | USA, Europe |
| Legacy of Ys: Books I & II | USA |
| Madden NFL 2005 | USA |
| Mario Kart DS | USA, Korea |
| Mario Kart DS (kiosk demo) | USA |
| Mario Slam Basketball | Europe, Japan |
| Marvel Super Hero Squad | USA, Europe, Korea |
| Marvel: Ultimate Alliance 2 | USA |
| MechAssault: Phantom War | USA, Europe |
| Mega Man Star Force 2: Zerker x Ninja | USA, Europe, Japan |
| Mega Man Star Force 2: Zerker x Saurian | USA, Europe, Japan |
| Mega Man Star Force: Dragon | USA, Europe, Japan |
| Mega Man Star Force: Leo | USA, Europe, Japan |
| Mega Man Star Force: Pegasus | USA, Europe, Japan |
| Mini Ninjas | USA, Europe |
| Moon | Europe |
| Moto Racer DS | USA, Europe |
| Naruto: Ninja Destiny | USA, Europe, Japan |
| Need for Speed Carbon: Own the City | USA, Europe |
| Need for Speed: Nitro | USA, Europe, Japan |
| Need for Speed: ProStreet | Europe, Korea |
| Need for Speed: Underground 2 | USA, Europe |
| Nicktoons Unite! | USA, Europe |
| Okamiden | USA, Europe, Japan |
| Open Season | USA, Europe |
| Orcs & Elves | USA, Europe |
| Over the Hedge | USA, Europe, Germany, France, Italy, Spain |
| Pac-Man World 3 | USA, Europe |
| Phantasy Star 0 | USA, Europe, Japan |
| Pokémon Black | USA and Europe, Germany, France, Italy, Spain, Korea |
| Pokémon Black 2 | USA and Europe, Germany, France, Italy, Spain, Korea |
| Pokémon Diamond | Germany, France, Italy, Spain, Japan, Korea |
| Pokémon Pearl | Germany, France, Italy, Spain, Japan, Korea |
| Pokémon Platinum | Germany, France, Italy, Spain, Korea |
| Pokémon White | USA and Europe, Germany, France, Italy, Spain, Korea |
| Pokémon White 2 | USA and Europe, Germany, France, Italy, Spain, Korea |
| Prey the Stars | USA, Europe, Japan |
| Race Driver: Create & Race | USA, Europe, Australia |
| Rayman DS | USA, Europe |
| Rayman Raving Rabbids | USA, Europe |
| Ridge Racer DS | USA |
| SBK: Snowboard Kids | USA, Europe, Japan |
| Sideswiped | USA, Japan |
| Skate It | USA, Europe |
| Sonic & SEGA All-Stars Racing | USA, Europe |
| Speed Racer: The Videogame | USA, Europe, Japan |
| Spider-Man: Shattered Dimensions | Europe |
| SpongeBob's Boating Bash | USA, Europe, Spain |
| Star Trek: Tactical Assault | USA, Europe |
| Star Wars: Battlefront: Elite Squadron | USA, Europe, Germany |
| Star Wars: The Force Unleashed | USA, Europe, Japan, Korea |
| Super Mario 64 DS | USA, Europe, Japan, Korea |
| Tales of Hearts: Anime Movie Edition | Japan |
| Tales of Hearts: CG Movie Edition | Japan |
| Tenchu: Dark Secret | USA, Europe, Japan |
| The Idolm@ster: Dearly Stars | Japan |
| The Wizard of Oz: Beyond the Yellow Brick Road | USA, Japan |
| Tomb Raider: Underworld | USA, Europe |
| Ys DS | Japan |
| Ys II DS | Japan |
| Zombie Shiki: English of the Dead | Japan |

The list also has 21 versions of DSiWare titles and 5 titles that share the code NTRJ.

## Games at 16:10 only

These patches also change something that cannot be calculated for 16:9.

| Game | Versions with a patch |
| --- | --- |
| Avalon Code | USA, Europe, Japan |
| Metroid Prime Hunters | USA, Europe, Japan, Korea |
| Metroid Prime Hunters: First Hunt | USA, Europe |
| Nostalgia | USA, Japan |

## If your game has no patch

Use **Wide 3D**, which needs none. If the game leaves out too much at the sides, a patch may be better, but it only fits one exact version. Open the **Display** tab of the game and set **Widescreen** to Off. If it says "no patch for this version (ABCE-1234)", that code names your copy. It helps to find out whether a patch can be added.

These published patches are left out:

| Patches | Reason | Examples |
| ---: | --- | --- |
| 37 | They do not say which version they are for | Mario Kart DS (Europe, Japan), Pokémon Diamond, Pearl, Platinum, HeartGold and SoulSilver (USA) |
| 24 | They swap the pictures of the two screens, so the pen would miss | Final Fantasy III, Dragon Quest IV to VI, Golden Sun: Dark Dawn |
| 144 | They add program code, follow pointers, check something else while the game runs, or write without checking first | Pokémon HeartGold and SoulSilver in other languages |

There is no published patch for Animal Crossing: Wild World, Phantom Hourglass or Spirit Tracks. New Super Mario Bros. needs a changed game file there, which this app does not support. Games that are drawn in 2D gain nothing from either way.

## How it works

### Wide 3D

A DS game sends the hardware more of its world than fits on the LCD, and the hardware cuts off what lies outside.

- The app moves this cut outwards, so 43 more DS pixels of the world remain on each side. It then draws the 3D picture 342 instead of 256 pixels wide.
- The hardware can also tell a game whether a box is in view. That test uses the wider cut too, so games that rely on it send the objects at the sides.
- The 2D layers stay on the LCD. Their fades, tints and windows go on beside it.
- If the game keeps a copy of the picture, it gets the middle.
- What lies only at the sides uses the memory for polygons that the LCD leaves over, and it costs the game no time.
- Many games do not even send what a DS would not show. [wide3d.txt](../app/src/main/assets/wide3d.txt) holds the places in memory where such a game keeps the limits of its view, one line per version. The app moves them in the same careful way as it uses the [patches](#patches). The list is this project's own work and does not come from TWiLight Menu++.
- A flat 3D picture at a border of the LCD ends there, and the game has nothing more to show of it. So the app looks at the rest of the scene. If the picture is behind the world, or one can see through it, it goes on beside the LCD. If such pictures hide at least two thirds of a border, that side is black. One can look past anything smaller, like a button.
- A 2D layer that covers most of a line goes on beside it, like clouds or a tint, unless it ends before the border on most of its lines, like a text box. Up to four empty pixels at a border count as a trimmed or torn edge, and the world goes on there.
- The other way round, a menu that covers the LCD often leaves one column of the world at the right border, because a window of the DS cannot include the last column. So a border only counts as open if more than four pixels of the world are visible there.
- A window can close in a black circle around the scene. Its arcs in the corners of the LCD tell how large the circle is, and the sides show the rest of it. Text boxes on the black bars of a film scene have round corners too, so only edges between black and the 3D world count.
- The sides open when there is enough to see in them. If everything around the scene is black, like around a small room, the smallest thing is enough.

[WideView.h](../app/src/main/cpp/renderer/WideView.h), [WideGeometry.h](../app/src/main/cpp/renderer/WideGeometry.h) and [SideCompositor.h](../app/src/main/cpp/renderer/SideCompositor.h) explain the parts, and [Prism Isle](../tools/panel-test/README.md#prism-isle) is the test scene. The idea of making the world narrower before the cut and drawing it wider again comes from [WideMelon](https://github.com/pruefsumme/widemelon).

### Patches

[widescreen.txt](../app/src/main/assets/widescreen.txt) has one line per version, named by its game code and the checksum in its header. The line lists the addresses in main memory where the game keeps its 4:3 ratio, each with the original and the new 16-bit number.

- The numbers are written between two pictures, and only if every number that belongs together still has a known value. Otherwise that part of the game is left alone.
- Off and Original write the game's own numbers back. The game file is never changed.
- [convert.py](../tools/widescreen/convert.py) makes the list from one pinned version of TWiLight Menu++. It runs every published patch and its converted line on the same made-up memory and stops if the results differ.
- [Widescreen.h](../app/src/main/cpp/renderer/Widescreen.h) explains the patch runner and the measurement. [Prism Road](../tools/panel-test/road.c) is the test scene.
