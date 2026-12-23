# Super Jump Third Palm CDAL Preview 4

**2.07.03.08-cdal-preview4** · Crimson Desert 2.07.03 on Steam for Windows x64

With Kliff, jump once from the ground and complete three successful downward Aerial Force Palms in the same airborne sequence. The third accepted action triggers the boost. With Damiane or Oongka, use native double jump.

## Build this edition

Run from the repository root in the x64 Visual Studio developer shell. Set CDAL_SDK to the extracted [CDAL SDK](https://github.com/cdal-dev/CDAL/releases) directory containing include and lib.

```bat
cmake -S variants/third-palm/cdal -B build/third-palm -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/third-palm
```

The build folder contains `SuperJump_ThirdPalm-cdal.asi`, `SuperJump_ThirdPalm-cdal.ini` and `modinfo.json`. The preset starts at BoostY=40.0. Keep any customized INI before upgrading. Activate only one Super Jump ASI at a time. Runtime requires a compatible ASI loader, official CDAL and matching data. The mod writes its log to `bin64/logs/SuperJump_ThirdPalm-cdal.log`.

## Verification

[Steam 2.07.03 offline checks](../../cdal/VERIFICATION-4090.md) passed. Live activation and gameplay for this preview are pending.

### Previous gameplay on Steam 2.07.01

The Kliff test recorded four boost starts at BoostY=5.0. The counter records the first write, so it cannot verify the remaining frames. Damiane and Oongka still need live checks. The clean template uses 40.0. Third Palm accepts 0.1 to 120.0 and keeps the last valid value after an invalid edit.

[Source](src/) · [Tests](tests/) · [Changes](CHANGELOG.md) · [CDAL requirements](cdal-port-plan.md) · [Shared build and test instructions](../../cdal/README.md) · [Notices](../../cdal/NOTICES.md)
