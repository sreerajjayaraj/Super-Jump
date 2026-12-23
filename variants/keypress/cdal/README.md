# Super Jump Keypress CDAL Preview 7

**1.5.99.10-cdal-preview7** · Crimson Desert 2.07.03 on Steam for Windows x64

Stand still. Hold Shift+C and tap Space, or hold LB+A for 1.5 seconds. Release fully between launches. Allow four seconds after an interaction. The manual trigger is fixed in this edition.

## Build this edition

Run from the repository root in the x64 Visual Studio developer shell. Set CDAL_SDK to the extracted [CDAL SDK](https://github.com/cdal-dev/CDAL/releases) directory containing include and lib.

```bat
cmake -S variants/keypress/cdal -B build/keypress -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/keypress
```

The build folder contains `SuperJump_Keypress-cdal.asi`, `SuperJump_Keypress-cdal.ini` and `modinfo.json`. The preset starts at BoostY=40.0. Keep any customized INI before upgrading. Activate only one Super Jump ASI at a time. Runtime requires a compatible ASI loader, official CDAL and matching data. The mod writes its log to `bin64/SuperJump_Keypress-cdal.log`.

## Verification

[Steam 2.07.03 offline checks](../../cdal/VERIFICATION-4090.md) passed. Live activation and gameplay for this preview are pending.

### Previous gameplay on Steam 2.07.01

Three keyboard launches and three controller launches delivered 30 of 30 requested frames. Six busy callbacks were deferred on keyboard. A controller interaction, movement or a blocked context can suppress a shortcut.

[Source](source/) · [Tests](tests/) · [Changes](CHANGELOG.md) · [CDAL requirements](cdal-port-plan.md) · [Shared build and test instructions](../../cdal/README.md) · [Notices](../../cdal/NOTICES.md)
