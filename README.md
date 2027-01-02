# Twinleaf DS

An Android 13 handheld fork of [melonDS Android 2.0.1](UPSTREAM.md). It keeps the upstream native core, JNI namespace, emulator clock, audio, library and storage picker. The Thor Dual preset adds independent physical display assignment, shared-frame rendering on two panels, configurable scaling and stylus handling. See [progress](docs/PROGRESS.md) and the [test report](docs/TESTS.md).

## Milestone 12 · a new look, and a library like a 3DS

![The library on both panels, in the light and in the dark look](docs/avd/library.jpg)

Your games are on the lower screen, and the upper one shows the chosen game with its last scene. All menus have a new, calmer look.

### The library

- Every game is a tile with its last scene. A game that you have not played yet shows its icon.
- The cross, the left stick or a tap chooses a game. **A**, **Continue** or a second tap starts it where you left it. **X** starts it over, and asks first.
- **L1**, **R1**, **Game settings** or a finger that stays on a tile opens the tabs of that game. They are the same as in a running game, except Textures. **B** goes back to the games. What you change there counts from the next start of the game.
- The **Game** tab has the name, the console, the GBA slot and the microphone. **States** starts the game from any of its states.
- Above the games are the search, the order and **Settings**, the page for all games. It has the dark look, a search for new games, the menu of the DS or DSi, DSiWare and the settings of the app. **Up** from the first row leads there.
- On one panel there are only the tiles, and the tabs open over them.

### Two looks

**System → Dark look** changes between them. The light one is calm and has the color of the game at the top. The dark one is like glass over a blurred picture of the game, and what is chosen has the game's color.

### The quick page

![The quick page and the states of a test scene](docs/avd/quick-page.jpg)

The **Games** tab of a running game begins with what you need most:

- **Resume**, **Quick save** and **Quick load** are large buttons. Quick save keeps one state and replaces the last one without a question. Quick load shows its picture and how old it is.
- Below them are **Reset**, **Stop** and the settings that you have pinned. At first these are **Picture**, to compare with Original, and **Volume**.
- **X** on a setting in another tab pins it, or takes it away again. So does a finger that stays on it. A pinned setting has a small pin beside its name, and it is pinned for all games.

### Save states

- Two big pictures are in a row, and the newest state comes first. Each picture is as sharp as the game was drawn.
- **New state** is always the first card. It uses the next free one of eight places.
- The pencil gives a state a name. The name stays when you save over the state, and goes when you delete it.
- The library has the same pictures and names, and can start a game from any state.
- A state from an older build has a coarse picture until you save over it.

Install the APK from the [newest pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-2-update-1-debug) over the previous build. It has the library, the two looks, the quick page, the new save states and everything from the milestones below. All of this was tested in the simulator only, and it has not been tried on a Thor yet. The [plan](docs/MILESTONE-12.md) has the owner's answers that it comes from, and what follows: a loading screen, movement and soft sounds.

## Milestone 8 · smooth letters and a tab for textures

![Texts with the letters of the game and with smooth ones](docs/avd/letters.jpg)

DS games write their texts with small pictures of letters, and a large panel shows every pixel of them. **Graphics → Letters → Smooth** draws them again with the clear typeface of your device, in the full resolution of the picture. Their place, size, thickness and color stay.

**Remastered** and **Re-Game** are two more looks with letters that were drawn for this app. Remastered is bold, and Re-Game is as thick as the letters of each game. They are in the code, and in no release yet. [Here they are side by side](docs/MILESTONE-8.md#remastered-and-re-game).

- The app reads the letters from the file of the game. Nothing in the file changes, and it needs no HD pack.
- It works with games that keep their letters in Nintendo's common format, and with Animal Crossing: Wild World. In every other game the row says that the letters stay as they are.
- Every game keeps its own choice, and all of them start with Original. A change shows at once behind the menu.
- Titles and buttons that are pictures keep their pixels, and so do texts in the 3D world.
- It needs OpenGL ES 3.1 and a 3D resolution of 2× or more. The letters of an HD pack come first.

Install the APK from the [newest pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-2-update-1-debug) over the previous build. It has everything from the milestones below too. This part was tested in the simulator and with five games on a Thor, there in a [separate test app](docs/DEVICE-TESTS.md). [Update 1](docs/MILESTONE-8.md#update-1--thinner-letters) made the letters less bold and was only tested in the simulator. A report from normal play is still open. The [plan](docs/MILESTONE-8.md#smooth-letters) says how it works and what stays as it is, and the [test report](docs/TESTS.md#milestone-8-part-1--smooth-letters) what was tested.

### All textures of a game, as the start of an HD pack

![The Textures tab beside the picture of a test scene](docs/avd/textures-tab.jpg)

**Textures** is a new tab in the menu of a running game. It shows every texture that the 3D scene has used since the start, those on the screens first. **Save file** writes all of them into a zip that works as an HD pack at once: every texture four times as large, with the original beside it. Paint over what you want to change, and import the zip under **Packs**.

- It works with every game that has 3D graphics. The graphics chip has to draw them, so choose **Enhanced** and a 3D resolution under **Graphics**.
- Backgrounds and figures of the 2D screens are not among them, and films are left out.
- The pictures belong to the makers of the game. Only share what you have drawn yourself.

This part was tested in the simulator, there also with five commercial games. It has not been tried on a Thor yet. The [plan](docs/MILESTONE-8.md#textures-tab) says how it works, the [pack guide](docs/packs/README.md#start-from-the-textures-of-a-game) how to make your own pack from the file, and the [test report](docs/TESTS.md#milestone-8-part-2--textures-tab) what was tested.

## Milestone 7 · sharper textures and light

Install the APK from the [newest pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-2-update-1-debug) over the previous build. It has everything from the milestones below too. The owner of this project has confirmed this milestone on a Thor. Its [update 1](docs/MILESTONE-7.md#update-1--a-faster-emulator), the faster emulator, needs 22 to 33 percent less power on that Thor in two games, [measured](docs/TESTS.md#on-the-thor-in-the-test-app) in a test app with the same code. The [plan](docs/MILESTONE-7.md) says how each part works.

### Sharper textures

![A sign, a tree and an eye with Original, Smooth and Sharp textures](docs/avd/textures.jpg)

DS games put small pictures on their 3D surfaces, and a DS shows their pixels as squares. **Graphics → Textures** draws them again with clean edges while you play. It needs no HD pack and is not made for certain games.

- **Original** keeps the squares of the DS. **Smooth** has soft borders, and **Sharp** has crisp ones.
- Every game keeps its own choice, and all of them start with Original. A change shows at once behind the menu.
- The images of an HD pack come first. Only what a pack leaves out is drawn again.
- 2D menus and texts do not change. Films keep their squares too, because they show something new all the time.

### Light

![An island and a shore, once as the DS shows them and once with all three kinds of light](docs/avd/light.jpg)

On a DS, things throw no shadows on each other. Three more rows in **Graphics** add light to the 3D world of a game:

- **Soft shadows** darkens corners and the ground under things, so that they stand on it.
- **Rim light** draws a thin light along the edges of figures and objects.
- **Sun shadows** puts a sun over the scene, and things throw a shadow on the ground.

Each one is Off at first, and Soft and Strong show at once behind the menu. Every game keeps its own choice. Menus, texts and everything else that a game draws flat stay as they are.

The sun may not fit every game. The app cannot know where a game has its own sun, so it also shines at night and in houses. If that looks wrong, switch only Sun shadows off.

Sharper textures and light need OpenGL ES 3.1. On the owner's Thor, games stayed as smooth as before with all of it switched on. If a game gets slower, use fewer of them or a lower 3D resolution.

### What a game costs

At the end of **Graphics**, **Speed** says how the game runs and how much work that is. The numbers here are only an example:

```
OpenGL 4×  ·  60 frames per second  ·  95% drawn within 0.6 ms
Last 60 s: 8.3 ms processor time per picture  ·  4.5 W  ·  battery 34 °C
```

- **Processor time per picture** is the work of all processor cores together for one picture of the game. Less is better for the battery.
- **W** is the power that the whole device takes from its battery, with both displays. The app cannot tell it while the charger is connected.
- Play for a minute and then open the menu, because the numbers come from the time since the menu was closed. Pauses and fast forward do not count.
- What a device does not report is left out.

Since [update 1](docs/MILESTONE-7.md#update-1--a-faster-emulator), the emulator inside the app is compiled like a finished app. Before that it was compiled without any optimization and needed more processor time for the same picture. On a Thor, that makes 22 to 33 percent less power in two games, and fast forward is 2.7 to 3.6 times as fast.

## Milestone 6 · one menu with tabs

Press **L3** in a game. One menu with tabs opens on the lower panel, and the game stays visible on the upper one. Every change counts at once. The [plan](docs/MILESTONE-6.md) shows what comes next. The owner of this project has confirmed it on a Thor.

Install the APK from the [newest pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m12-part-2-update-1-debug) over the previous build. It has everything from the milestones below too. It also fixes a sound fault: in Milestone 5 and its update 1, a new volume during a game made it silent until the next pause.

![Games, states, graphics and controls in the new menu](docs/avd/menu.jpg)

- **L1** and **R1** change the tab. The cross or the left stick moves, and left and right change a value. **A** chooses. **B**, L3 or the X goes back to the game. Everything works by touch too.
- **Games** is [the quick page](#the-quick-page), with the last played games below it. **States** has the [save states](#save-states).
- What cannot be undone asks first. Press the red button again to do it.
- A game that is not running has the same tabs, see [the library](#the-library).

### One panel

This part is for playing with one panel: **Display → Panels → One**, or the other panel is off. On a Thor, its first build could crash when you go back to Both. The newest pre-release has [a fix](docs/MILESTONE-6.md#back-to-both-panels), and the owner of this project has confirmed it on a Thor.

![Four ways to show both screens on one panel, and the menu beside the game](docs/avd/one-panel.jpg)

- **Display → Screens** puts one large screen with a small one in a corner, both stacked, or both side by side. You choose the size and the corner of the small screen, or the gap between two of the same size. This counts for all games.
- **Large screen** and **Turn** belong to the game. Games that are held like a book mostly need **Stacked** and **270°**. Touches, the cross and the sticks turn along.
- The menu takes one half of the panel, and the game stays visible beside it. Hold **Y** or a finger on the picture to see it in full size.
- **R3** still swaps the two pictures.
- A finger on a small top screen reaches the touch screen below it, because the top screen of a DS cannot feel a touch.

The steps for older builds below use the names of the old menu and the old profile page. This is where things are now:

| Before | Now |
| --- | --- |
| Hold a card → Profile | Hold a tile: the tabs of the game |
| The gear of a game | Game |
| Graphics → Widescreen, Save & play | Display → Widescreen |
| Graphics → Original, Use profile | Graphics → Picture |
| Graphics → HD pack, Profile → Import zip | Packs |
| Tools → Display → Classic, Touch Focus | Display → Upper screen |
| Tools → Display → Match physical widths | Display → Same size on both panels |
| Tools → Display → Assign displays, Single screen | Display → Which panel is which, Panels |
| Profile → stick steering, cursor, stylus pad | Controls |
| Profile → Import profile, Export, Reset | System → Game profile |

### Continue where you left off

The next time you open a game, it goes on at the same spot. It does not matter how you left it: **Games → Stop**, Home, sleep, another game, or swiping the app away. The owner of this project has tried it on a Thor. It worked, except for one start that said it could not go on. [The fix](docs/MILESTONE-6.md#continue-where-you-left-off) is in the newest pre-release, and the owner has confirmed it too.

![A game that goes on, the question about a changed save file, the card in the States tab and the switch in the System tab](docs/avd/continue.jpg)

- To start a game from its beginning, press **Reset** in the Games tab.
- If the save file has changed since then, the app asks. **Use save file** starts the game from the beginning with this save file. **Continue** goes on where you left off and brings back the save file from back then.
- The last card in the **States** tab shows the place. So does the **Game** tab in the library, where **Start over** starts the game from its beginning.
- **System → Continue where you left off** turns it off.
- Keep saving inside your games. A later build may not be able to read a place from this one.
- Each game needs about 20 MB for it. It does not work in hardcore mode and in DSi mode.

### RetroAchievements

Achievements work in casual mode, also with Wide 3D or a widescreen patch. Sign in under **Settings → RetroAchievements**. The device has to be online when a game starts. **Games → Achievements** in the menu shows the list.

**Leave Hardcore mode off.** RetroAchievements allows it only in [apps it has approved](https://docs.retroachievements.org/general/hardcore-compliance-requirements), and this one is not. Hardcore unlocks from other apps can get an account [taken off the leaderboard](https://docs.retroachievements.org/guidelines/users/global-leaderboard-and-achievement-hunting-rules).

This was tested in the simulator with made-up achievements and a stand-in for the server, not with a real account.

## Milestone 5 · widescreen without a patch

**Wide 3D** shows more of the 3D world on the left and right of any DS game that has one, also if the game is played on the touch screen. The app draws the extra part itself. Health bars, maps and text keep their shape, touch stays exact, and the ROM is not changed. The [widescreen guide](docs/WIDESCREEN.md) explains the limits.

The first version had wrong sides in The Legend of Zelda: Phantom Hourglass, as the owner of this project reported from a Thor. [Update 1](docs/MILESTONE-5.md#update-1) fixes the faults that showed up with that game in the simulator. The owner has confirmed them on a Thor, on land in this game. [Update 2](docs/MILESTONE-5.md#update-2) fixes what showed up with Animal Crossing: Wild World, and the owner has confirmed that on a Thor as well. In Phantom Hourglass trees and bushes still vanished at some places. [Update 3](docs/MILESTONE-5.md#update-3) is about that. The owner has confirmed it on a Thor as well. **No other commercial game has been tested.**

![Prism Isle at 4:3 and with Wide 3D](docs/avd/isle-compare.jpg)

1. Install the APK from the newest pre-release over the previous build. Copy **Isle.nds** from the [update 3 pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m5-update-3-debug) to your DS folder and refresh the library. You can also [build the scene](tools/panel-test/README.md#prism-isle) yourself.
2. Open **Prism Isle**. The island is on the lower screen. Press **L3 → L1** for Graphics, change **Widescreen** to Wide 3D and choose **Save & play**.
3. Press **R3**. The island should fill the upper screen, with a white ball, trees and a post on each side. The three hearts keep their shape and place.
4. Tap the gems in the middle of the upper screen. The one you tap should turn white.
5. DS X changes the view and DS B the effect. DS Start opens a flat menu, which should be 4:3. DS Select shows 3D on both screens. Nothing should flicker. The effects from Sprites to Circle are what went wrong in the first version. They should look like the lower pictures [here](docs/avd/isle-sides.jpg).
6. **Original** in Graphics returns to 4:3. **Use profile** brings the wide picture back.
7. Try your own games the same way. For Phantom Hourglass or Spirit Tracks, press **R3** so that the touch picture is on the upper screen. Look for things that are missing, cut or smeared at the sides, or appear late there.

## Milestone 4 · widescreen for commercial games

Twinleaf DS can show the 3D world of 110 DS games in 16:10 or 16:9 with a patch. The game itself draws more of its world on the left and right, and the ROM is not changed. The [widescreen guide](docs/WIDESCREEN.md#games-at-1610-and-169) lists the games and explains the limits. The feature has been tested with the original scene below. **No commercial game has been tested yet.**

![Prism Road at 4:3, 16:10 and 16:9, and its menu, which stays 4:3](docs/avd/road-compare.jpg)

1. Download the files from the [Milestone 4 pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m4-debug). Install **Twinleaf-DS-debug.apk** over the previous build. Copy **Road.nds** to your DS folder and refresh the library. You can also [build the scene](tools/panel-test/README.md#prism-road) yourself.
2. Open **Prism Road**. Press **L3 → L1** for Graphics, change **Widescreen** to 16:9 and choose **Save & play**. The sun should stay round, two posts should appear on each side, and the lower screen should say 1.778.
3. DS Start opens a flat menu, and DS Select plays a film scene for three seconds. Both should switch to 4:3 by themselves, and the road should come back wide.
4. **Original** in Graphics returns to 4:3 and 1.333. **Use profile** brings the wide picture back.
5. Try one of your own games from the list the same way. If its Widescreen button says **No patch**, open **Profile** and note the code next to it, such as ABCE-1234. It names your version of the game.

## Milestone 3 part 3 · HD packs

An HD pack replaces a game's textures and bitmap letters with sharper versions while it runs. The ROM is not changed. The [pack guide](docs/packs/README.md) covers the format, the limits and how to make a pack. [Prism Gallery](tools/panel-test/README.md#prism-gallery) is an original test scene with a matching pack.

![The same scene without and with the pack](docs/avd/gallery-compare.jpg)

1. Download the files from the [part 3 pre-release](https://github.com/aquabender/dsEmuRemastered/releases/tag/twinleaf-m3-part3-debug). Install **Twinleaf-DS-debug.apk** over the previous build. Copy **Gallery.nds** to your DS folder and refresh the library. Keep **prism-gallery-hd.zip** and **gallery.json** in Downloads.
2. Hold the **Prism Gallery** card and choose **Profile**. Use **Import profile** for gallery.json. Then choose **HD pack → Import zip**, pick the zip and **Save**. The profile asks for 4× 3D and the Sharp filter on both LCDs.
3. Play. The room and the text should be smooth. Three things keep their DS pixels on purpose: the ORIGINAL sign, the `&` in the text, and the banner once it turns gold.
4. On the lower LCD, **Spin** turns the crate and **Palette** changes the banner and the colored line of text. **Move** puts the art somewhere else in video memory, and only the VRAM label should change. **Reset** returns to the start.
5. Press **L3 → L1** for Graphics. It counts the textures and letters the pack is replacing. **Original** shows the game without the pack, and **Use profile** brings it back. **HD pack** switches between installed packs, and **Save & play** applies the choice.

Packs need OpenGL ES 3.1 and an exact ROM match. Simulator results and the open Thor checks are in the [test report](docs/TESTS.md#milestone-3-part-3--hd-packs).

## Milestone 3 part 2 · widescreen

Install this branch's updated debug APK over the graphics preview. Add **Horizon.nds** to your DS folder and refresh the library. Use the [build instructions](tools/panel-test/README.md#prism-horizon) if building from source. Keep [horizon.json](docs/profiles/horizon.json) in Downloads.

1. Open **Prism Horizon**. The default camera is 4:3. The lower map says **CLASSIC**. Import horizon.json under **Profile → Import profile** and choose **Save**. During play, **L3 → R1 → Profile** opens the editor.
2. The map should say **WIDE**. Look for the gold and teal beacons at the left and right edges, a round sun and the same vertical framing. Drag across the lower map to move the crystal. DS X spins and DS A resets.
3. DS Start opens and closes a 4:3 pause scene. DS Select plays a fixed 4:3 shot for 180 emulated frames. Both return to the wide camera. R3 swaps the LCDs and the touch map follows its image.
4. **L3 → L1 → Original** returns to 4:3 software with nearest sampling. **Use profile** restores the saved camera. To change *only* the framing, cycle **Camera** under Graphics and select **Save & play**. This also enables widescreen without importing JSON on the supported build.

The camera is specific to this original test program. Prism Ridge, Panel Test and other games keep their existing framing. The [test report](docs/TESTS.md) separates simulator results from the remaining Thor checks. Commercial games use the [patches from Milestone 4](docs/WIDESCREEN.md).

## Milestone 3 · graphics preview

Install the debug APK over Milestone 2 with the same signing key. The original Twinleaf.nds is unchanged. To test real DS 3D geometry, build [Prism Ridge](tools/panel-test/README.md) or use the matching Prism.nds from the local test bundle. Copy that file to the DS folder and refresh the library. The optional [prism.json](docs/profiles/prism.json) goes in Downloads. Import it under **Prism Ridge → Profile**, then Save.

1. Launch Prism Ridge. Press **L3** to pause, then **L1** from Game to open **Graphics**. This tab appears for identified ROMs. Cycle a setting with A or touch. **Save & play** commits those choices for the game. B discards the draft. **Global video** opens the inherited video preferences.
2. Start with 2× internal 3D on devices with OpenGL ES 3.1 or newer, Sharp on the top LCD and Nearest on the touchscreen. Try larger scales one step at a time. The 3D scale changes native polygon rasterization. The two filters change how finished LCDs reach the panels. They do not replace textures or redraw fonts. The 1× GL option still uses OpenGL. Software stays at native resolution.
3. Press **L3 → L1 → A** to switch to **Original**. Repeat to use the saved profile. This temporary comparison uses 1× software rendering and nearest sampling, keeping the same layout and input settings. Look for the [Graphics tab](docs/avd/prism-graphics.png) on the lower display. For a persistent reset, use Profile and reset individual fields or remove that game's profile. The two LCD filters follow the game images across R3 swaps.
4. In Prism Ridge press DS X to spin and DS A to reset the view. Let it run before pausing. The Graphics tab shows configured rendering mode, last emulation FPS and the 95th percentile of CPU submission times over up to 240 recent valid frames across the active surfaces. This includes buffer swaps and excludes physical scanout. See [measurement notes](docs/TESTS.md) for limitations and the physical test sequence.

## Handheld controls and profiles

Keep your game directory and saves. The Panel Test JSON example is optional and opens from Profile → Import profile.

- Move between the games with the D-pad and start the selected one with A. L1 or R1 opens [the tabs of the game](#the-library), B returns. The [dark look](#two-looks) is under **System**, and in the library under **Settings**.
- Open the menu with L3, Mode or Android Back. The [table above](#milestone-6--one-menu-with-tabs) shows where everything is. The settings for all games, the button mapping and the cheat list still open as Android screens and come back to the menu.
- **Display → Upper screen** puts the touch LCD on the upper panel for this game. R3 swaps at any time during play. **Same size on both panels** shows two rulers. Reduce the physically wider LCD until the marks align, then Save. Reset and Save to remove trim. Trimming uses fractional scaling on that LCD.
- **Controls → Left stick → Stylus** steers with the left stick. The small picture shows the circle and the stylus. Try the stick right there, or tap the picture to move the center. In the game a stroke starts outside the dead zone. Lift the stick to neutral after direct touch. The right stick can move a cursor, and its button draws. With the touch LCD above, hold L2 or R2 and drag across the lower panel to use it as a pad. Pad and cursor never share a button.
- **System → Game profile** exports, imports or resets all choices for a game. See the [profile format, schema and Panel Test example](docs/profiles/README.md). A file hash check can take time on large games. Unverified files use global defaults. The widescreen settings 16:10 and 16:9 need a [patch for the exact version](docs/WIDESCREEN.md) of the game. Wide 3D does not.

## Build and install

Use JDK 21, Android SDK 36, Android build tools 36.0.0, NDK 28.0.13004108 and CMake 3.22.1. Set JAVA_HOME and ANDROID_HOME. This workspace has both under the parent directory.

```powershell
# From TwinleafDS in this Windows workspace
$env:JAVA_HOME = (Get-Item ../jdk-21*).FullName
$env:ANDROID_HOME = (Get-Item ../sdk).FullName
$env:GRADLE_USER_HOME = (Get-Item ../gradle-cache).FullName
git submodule update --init --recursive
.\gradlew.bat --max-workers=4 :app:assembleGitHubProdDebug :app:testGitHubProdDebugUnitTest
& "$env:ANDROID_HOME/platform-tools/adb.exe" install -r app/build/outputs/apk/gitHubProd/debug/app-gitHub-prod-debug.apk
```

On Linux or macOS use your SDK and JDK paths and `./gradlew`. For an offline install copy the APK to the Thor, open it in Files and approve installation when prompted. The debug package is `io.github.aquabender.twinleaf.dev`. Use the same signing key to update in place.

## Play

1. Open **Twinleaf DS**. Choose **Set ROM directory**, select a dedicated folder of your own software and grant access. Select a game. An [original test program](tools/panel-test/README.md) is included as source.
2. On Thor the physical upper LCD should show the DS top, regardless of launch panel. For unknown displays choose which symbol is above the other. The triangle identifies the host. Only the LCD with touch content accepts the stylus.
3. **R3** swaps the images. **L3**, Mode or Android Back opens the menu. In the **Display** tab, **Which panel is which** corrects the panel order, and **Panels → One** puts both LCDs on [one panel](#one-panel). **Whole pixels** is there too. **Average fingers** is in the **Controls** tab.
4. D-pad and left stick move. The east, south, north and west buttons map to DS A, B, X and Y with Android standard button positions. L1/R1, Start and Select map directly. Remap keys under controller settings if the system swaps labels or intercepts Mode. Thor Dual keeps both images clear of virtual buttons.
5. Save in the game and leave it with **Games → Stop** in the menu. The next start [goes on from there](#continue-where-you-left-off). Default save RAM and states use the package's external files directory under `Android/data/io.github.aquabender.twinleaf.dev/files/saves`. Back up before uninstalling. Avoid sharing folders with upstream or importing states from different builds. Equal ROM filenames can collide in the same save folder. Select a separate directory in save settings if needed.

## Troubleshooting

The debug **Twinleaf · Panel test** launcher runs without a ROM. A swaps, X assigns, and the same controls are available at the top of the host. Its frame numbers count diagnostic ticks. To troubleshoot a missing LCD, turn on both displays, reopen the app and use **Display → Which panel is which**. If Android refuses the window, both images remain on the host. Reconnect the display and choose it there again. **System → Last problem** then says what went wrong, and **Last crash** why the app ended. **Last problem** also has the reason if a switch in **Graphics** does nothing because the graphics chip refuses it. **Share** there gives you the text for a report. A virtual overlay cannot verify a physical touchscreen or panel latency.

## Source and attribution

Keep the [license](LICENSE), [upstream credits](UPSTREAM.md) and submodule notices with the project. The [widescreen patches](app/src/main/assets/widescreen.txt) are converted from [TWiLight Menu++](https://github.com/DS-Homebrew/TWiLightMenu), which is also GPL-3.0. Their addresses and 16:10 values are the work of its contributors. Wide 3D uses the idea of [WideMelon](https://github.com/pruefsumme/widemelon) (GPL-3.0-or-later) by pruefsumme, which is to make the 3D world narrower before the hardware cuts it and to draw it wider again. For any distributed build, supply the exact fork revision, source of all pinned submodules including nested ones, local modifications and these build instructions alongside the APK. Check the revision with `git rev-parse HEAD` and `git submodule status --recursive`. Build from that checkout with the task above. Keep games, dumps, saves and private keys out of source distribution. The letters of the menus are [Nunito](https://github.com/google/fonts/tree/main/ofl/nunito) by The Nunito Project Authors, under the [SIL Open Font License](app/src/main/assets/fonts/nunito-license.txt).
