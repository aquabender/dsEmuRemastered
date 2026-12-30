# Tests on the owner's Thor

The simulator cannot tell how fast the Thor is, how warm it gets or how its graphics chip draws. On 2026-12-29 the owner connected their Thor to the PC with USB debugging and answered five questions about it:

| Question | Their choice |
| --- | --- |
| A separate app for the tests? | Yes, beside the app they play with, so that this one stays as it is |
| Which games may it run? | This project's test scenes, and copies of the owner's games, two at first and five since 2026-12-30. The copies are deleted from the Thor after each session |
| When may the tests use the Thor? | Whenever a test needs it, as long as it is plugged in. The owner widened this later the same day. At first it was only when they said that it is free |
| What comes first? | Speed and heat, the old build against the new one |
| May published builds go into the owner's own app over the cable? | Yes, but only after they said that the build may be published |

## The test app

**Twinleaf Test** is the same app with another ID (`io.github.aquabender.twinleaf.test`), so Android keeps it apart from the owner's app, with its own settings, profiles, saves and states. It is never part of a release.

```powershell
.\gradlew :app:assembleGitHubProdDebug -PtestApp
```

It has a manifest of its own in `app/src/testApp`. That adds a file provider, so that a script can start a game from the app's private storage. The normal app does not have it.

With `-PplainEmulator` too, the emulator inside is compiled without optimization, as in every build before [update 1 of Milestone 7](MILESTONE-7.md#update-1--a-faster-emulator). That is only there to compare.

## Rules for every script

1. It only installs, starts, stops and changes the test app. It reads the ID of an APK before it installs it.
2. It stops if another Twinleaf is open, or if the device is off or locked.
3. It changes no setting of the device, and it never answers a question of the system. If the Thor asks something, the owner decides.
4. Games, states and saves go into the private storage of the test app, where no other app can read them. It is emptied at the end, also after an error.
5. Every call of adb names its device, because the simulator can be connected at the same time. The serial number of the Thor is not written down anywhere.

## Speed and heat

`tools/device/speed_test.py` plays the same places with two builds by turns:

```powershell
python -B tools/device/speed_test.py <adb serial> scenes before=old.apk after=new.apk
python -B tools/device/speed_test.py <adb serial> scenes before=old.apk after=new.apk --heat 8
```

- For each place it writes down the processor time per second, how evenly the pictures come, how fast the processor cores run, how busy the graphics chip is, the power and the temperatures. Then it switches fast forward on and takes nine pictures of the app's speed display. Look at these pictures for the numbers.
- With `--heat` it plays the first place for several minutes with each build. In between it waits until the device is as cool as at the start, for 15 minutes at most.
- It keeps a picture of every place, to see that the right one was measured. It stops when no game is running.
- Instead of `scenes`, it takes a file with other places. For the owner's games, that file, the states and all pictures stay outside of the repository.
- **Power works over the cable too.** The Thor tells how much comes in through USB and how much goes into its battery. The difference is what the whole device uses, with both displays. **L3 → Graphics → Speed** says it when the cable is off.
- The display has to stay on. The app and the script see to that, but the owner has to unlock the Thor once and leave it open.

In the simulator, a fresh app asks which panel is the upper one. On a Thor it knows that from the names of the panels.

The four test programs that need no app also run on a real device: `tools/widescreen/test_widescreen.py`, `tools/states/test_states.py`, `tools/light/test_light.py` and `tools/textures/test_textures.py`, each with the serial of the device. They put one program into the folder for temporary files and delete it again.
