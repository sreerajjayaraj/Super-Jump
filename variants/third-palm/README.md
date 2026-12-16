# Super Jump Third Palm 2.07.01.05rc1

Standalone for Steam 2.07.01. Maintained by sreerajjay (SrJ). Original concept by dukusmaximus.

With Kliff, jump once from the ground and perform three successful downward aerial Force Palms in the same sequence. With Damiane or Oongka, use the native double jump. The trigger follows native actions. The tested True Double-Jump and Age of Magic charts are recognized. A separate data merge may be necessary when multiple mods replace the same charts.

## Build

Use the [full repository and Windows toolchain](../../BUILD.md). From this folder, Build.cmd builds the ASI and runs CTest. See the [Third Palm build notes](BUILD.md). The output is `build/SuperJump_ThirdPalm.asi`.

[Source](src/) · [Tests](tests/) · [Changes](CHANGELOG.md) · [Configuration example](SuperJump_ThirdPalm.ini.example)

## Configuration

Use only one Super Jump variant. Keep `SuperJump_ThirdPalm.ini` beside `SuperJump_ThirdPalm.asi`. The example starts at BoostY=40.0. Save and wait one second before starting a new jump.

In logs/SuperJump_ThirdPalm.log, match BOOST_QUEUED and BOOST_DELIVERY by request ID. BOOST_APPLIED records the first write. A complete default request has applied=5/5.
