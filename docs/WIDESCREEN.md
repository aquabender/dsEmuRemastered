# Widescreen

Twinleaf DS can show the 3D world of 110 DS games wider than 4:3. The game itself draws the extra part of its world on the left and right. Nothing is stretched or cut off to get there, and your game file never changes.

**Not tested yet.** The patches come from [TWiLight Menu++](https://github.com/DS-Homebrew/TWiLightMenu), where their authors made them for the 16:10 screen of the 3DS. This project has only tested its own scene, Prism Road. Every commercial game below is unverified in this app until someone reports a result.

![Prism Road at 4:3, 16:10 and 16:9, and its menu, which stays 4:3](avd/road-compare.jpg)

## Turn it on

1. Start the game and open the quick menu with L3 or Back.
2. Go to **Graphics** with L1 and choose **Widescreen**. It switches between Off, 16:10 and 16:9.
3. Choose **Save & play**.

The choice belongs to the game's profile, so you can also set it with **Profile** in the library. **Original** in Graphics always brings back the untouched 4:3 picture.

The line above the buttons says what is happening:

| Text | Meaning |
| --- | --- |
| Widescreen 16:9 or 16:10 | The picture you see is wide |
| Widescreen is ready. This scene is 4:3 | The patch is active, but this menu or scene is not drawn wide |
| Widescreen is waiting for the game | The part of the game with the camera is not loaded yet, or this copy was changed |
| Widescreen is off in hardcore mode | RetroAchievements hardcore mode does not allow changes to a game |

## What to expect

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

## If your game is missing

A patch only fits one exact version of a game. Open **Profile** for the game. If it says **No patch for this version (ABCE-1234)**, that code names your copy. It helps to find out whether a patch can be added.

These published patches are left out:

| Patches | Reason | Examples |
| ---: | --- | --- |
| 37 | They do not say which version they are for | Mario Kart DS (Europe, Japan), Pokémon Diamond, Pearl, Platinum, HeartGold and SoulSilver (USA) |
| 24 | They swap the pictures of the two screens, so the pen would miss | Final Fantasy III, Dragon Quest IV to VI, Golden Sun: Dark Dawn |
| 144 | They add program code, follow pointers, check something else while the game runs, or write without checking first | Pokémon HeartGold and SoulSilver in other languages |

There is no published patch for Animal Crossing: Wild World, Phantom Hourglass or Spirit Tracks. New Super Mario Bros. needs a changed game file there, which this app does not support. Games that are drawn in 2D gain nothing from a wider camera.

## How it works

[widescreen.txt](../app/src/main/assets/widescreen.txt) has one line per version, named by its game code and the checksum in its header. The line lists the addresses in main memory where the game keeps its 4:3 ratio, each with the original and the new 16-bit number.

- The numbers are written between two pictures, and only if every number that belongs together still has a known value. Otherwise that part of the game is left alone.
- Off and Original write the game's own numbers back. The game file is never changed.
- [convert.py](../tools/widescreen/convert.py) makes the list from one pinned version of TWiLight Menu++. It runs every published patch and its converted line on the same made-up memory and stops if the results differ.
- [Widescreen.h](../app/src/main/cpp/renderer/Widescreen.h) explains the patch runner and the measurement. [Prism Road](../tools/panel-test/road.c) is the test scene.
