# Twinleaf DS ? Milestone 1

Branch `thor-dual-screen`. Local commits only. Origin is https://github.com/aquabender/dsEmuRemastered.git and upstream is https://github.com/rafaelvcaetano/melonDS-android.git.

## Starting point

- Android 2.0.1 at 5ec3648d68382dea9c17d6fbf02544e5c2c0afed
- melonDS-android-lib 654270ec019d7311366c5efc09bb1359e8c6223e
- faad2 2653c918d788c5dc83826c97aaa4de4dd8931a8b
- oboe a81bb9f87d4105b84b682685d3bfbb5beca371d1

Installed JDK 21, Android SDK 36, build tools 35 and 36, NDK 28.0.13004108 and CMake 3.22.1 in the parent workspace. Launched the unchanged GitHubProdDebug build. No Thor attached at setup.

## Trace

FrameRenderCoordinator coalesces queued requests and calls MelonEmulator.presentFrame once. Its callback hands the same texture to each EmulatorSurfaceView. DSRenderer samples separate LCD UVs into the rectangles from RuntimeLayoutView. ExternalPresentation is non-focusable. Its controls share the host MelonTouchHandler through TouchscreenInputHandler. Upstream drops CANCEL and uses the first eligible display. The default save preference permits writes beside ROMs.

Next work covers identity, save isolation, physical assignment, touch release, tests and APK verification. Hardware acceptance remains open.

## Original homebrew

Built tools/panel-test with NDK clang for ARM7 and ARM9. Only source and instructions are tracked. Runtime checks follow the app build.

## Coexistence

Changed app/build.gradle.kts, launcher resources, manifest and save preferences. Debug ID io.github.aquabender.twinleaf.dev. JNI namespace retained. App-specific saves by default. The startup authority, launcher actions and ROM shortcuts already derive from the package.

Baseline assembleGitHubProdDebug passed for all three ABIs. Retained a local comparison APK outside Git.
