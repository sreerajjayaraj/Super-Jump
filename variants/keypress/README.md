# Super Jump Keypress 1.5.99.4

Standalone for Steam 2.07.01. Maintained by sreerajjay (SrJ). Original concept by dukusmaximus.

Stand still. Hold Shift + C and press Space, or hold Xbox LB + A for 1.5 seconds. Release the controls before repeating. A short controller interaction can start a four-second lockout. After grappling, wait for a new valid movement sample.

## Build

Use the [full repository and Windows toolchain](../../BUILD.md). From this folder, Build.cmd builds the ASI. Run Test.cmd afterward to exercise the input, movement and delivery cases. The output is `release/SuperJump_Keypress.asi`.

[Source](source/) · [Tests](tests/) · [Changes](CHANGELOG.md) · [Configuration example](SuperJump_Keypress.ini.example)

## Configuration

Use only one Super Jump variant. Keep `SuperJump_Keypress.ini` beside `SuperJump_Keypress.asi`. The example starts at BoostY=40.0. Save and wait one second before starting a new jump.

The example uses five boost frames. Change BoostY for vertical strength. Input diagnostics and simulated crouch are off in the example.
