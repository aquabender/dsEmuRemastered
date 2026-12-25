# Twinleaf game profiles

Pause a DS game and choose Tools → Profile, or choose Profile in the library. Touch Focus + stick steering is a one-tap preset, then Save commits it to this ROM only. Back discards edits. To return to inherited settings, reset one row or all overrides. Remove game profile deletes its imported values and local overrides. R3 is a temporary swap. The ROM is never modified.

The supplied [test profile](panel-test.json) targets the exact original Panel Test binary published in the Milestone 1 release. Copy the JSON to Android storage and choose Import while editing the matching game. Review it and save. Import replaces the draft only. The full SHA-256 of the decompressed game, four-byte game code (non-alphanumeric bytes normalized to #), final region character and header byte 0x1E must match. Generic homebrew is distinguished by digest. Another build of Panel Test needs its own profile.

## Format

Use [schema.json](schema.json). A v2 document is bounded to 16 KiB on import. Unsupported fields and unsupported versions are rejected. v1 uses deadZonePercent instead of deadZone and has no overrides. The reader migrates that field on import. Only reserved identifiers are stored for camera rules, visual packs or patches. They have no executable effect. Enhanced projection is unavailable, so the original image stays 4:3.

The emulator uses existing global display and gamepad settings, then applies the matching profile's values and finally its overrides. Missing layout and steering fields default to Classic and normal game controls. Values and overrides share these units.

| Field | Meaning |
| --- | --- |
| layout | 0 Classic, 1 Touch Focus |
| steering | 0 controller, 1 left stick to stylus |
| centerX, centerY | DS pixels, default 128 and 96 |
| radius | DS pixels, default 64 |
| deadZone | Percentage of radial travel, default 12 |
| curve | Response exponent times 100, default 100 |
| cursor | 0 controller, 1 right-stick cursor |
| press | 0 R2, 1 L2, 2 R1, 3 L1 |
| pad | 0 off, 1 hold L2, 2 hold R2 |

Use different press and pad triggers. Direct touch takes priority. Let the stick return to neutral before resuming synthetic touches. Steering is opt-in because different games use different origins and gestures.
