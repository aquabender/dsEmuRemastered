# Twinleaf DS

An Android 13 handheld fork of [melonDS Android 2.0.1](UPSTREAM.md). It keeps the upstream native core, JNI namespace, emulator clock, audio, library and storage picker. The Thor Dual preset adds independent physical display assignment, shared-frame rendering on two panels, configurable scaling and stylus handling. See [progress](docs/PROGRESS.md) and the [test report](docs/TESTS.md).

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
3. **R3** swaps the images. **L3**, Mode or Android Back opens pause. In **Thor Dual**, choose **Assign displays** to correct the panel order, **Auto** to forget the assignment or **Single screen** to stack the LCDs. Toggle integer scaling or multi-finger averaging here. To restore Classic select Auto, confirm the panels if asked, then swap once if the grid is above the cursor.
4. D-pad and left stick move. The east, south, north and west buttons map to DS A, B, X and Y with Android standard button positions. L1/R1, Start and Select map directly. Remap keys under controller settings if the system swaps labels or intercepts Mode. Thor Dual keeps both images clear of virtual buttons.
5. Save in-game and exit cleanly through pause. Default save RAM and states use the package's external files directory under `Android/data/io.github.aquabender.twinleaf.dev/files/saves`. Back up before uninstalling. Avoid sharing folders with upstream or importing states from different builds. Equal ROM filenames can collide in the same save folder. Select a separate directory in save settings if needed.

## Troubleshooting

The debug **Twinleaf · Panel test** launcher runs without a ROM. A swaps, X assigns, and the same controls are available at the top of the host. Its frame numbers count diagnostic ticks. To troubleshoot a missing LCD, turn on both displays, reopen the app and use Assign displays. If Android refuses the window, both images remain on the host. Reconnect or use Auto to retry. A virtual overlay cannot verify a physical touchscreen or panel latency.

## Source and attribution

Keep the [license](LICENSE), [upstream credits](UPSTREAM.md) and submodule notices with the project. For any distributed build, supply the exact fork revision, source of all pinned submodules including nested ones, local modifications and these build instructions alongside the APK. Check the revision with `git rev-parse HEAD` and `git submodule status --recursive`. Build from that checkout with the task above. Keep games, dumps, saves and private keys out of source distribution.
