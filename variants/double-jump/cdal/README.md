# Super Jump Double Jump CDAL Preview 7

**1.5.98.10-cdal-preview7** · Crimson Desert 2.07.03 on Steam for Windows x64

Press Jump once from the ground, release, then press again while airborne within 900 ms. The supplied preset uses Space or Xbox X. Holding the button counts once. Keep TriggerMode=InputDoubleJump for that behavior.

## Build this edition

Run from the repository root in the x64 Visual Studio developer shell. Set CDAL_SDK to the extracted [CDAL SDK](https://github.com/cdal-dev/CDAL/releases) directory containing include and lib.

```bat
cmake -S variants/double-jump/cdal -B build/double-jump -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/double-jump
```

The build folder contains `SuperJump_DoubleJump-cdal.asi`, `SuperJump_DoubleJump-cdal.ini` and `modinfo.json`. The preset starts at BoostY=40.0. Keep any customized INI before upgrading. Activate only one Super Jump ASI at a time. Runtime requires a compatible ASI loader, official CDAL and matching data. The mod writes its log to `bin64/SuperJump_DoubleJump-cdal.log`.

## Verification

[Steam 2.07.03 offline checks](../../cdal/VERIFICATION-4090.md) passed. Live activation and gameplay for this preview are pending.

### Previous gameplay on Steam 2.07.01

Five controller launches delivered all 25 requested frames. Four busy callbacks were deferred. Keyboard double presses and the exact apex case still need a live check. The contact tests cover zero or stale vertical speed.

[Source](source/) · [Tests](tests/) · [Changes](CHANGELOG.md) · [CDAL requirements](cdal-port-plan.md) · [Shared build and test instructions](../../cdal/README.md) · [Notices](../../cdal/NOTICES.md)
