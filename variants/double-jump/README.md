# Super Jump Double Jump 1.5.98.4

Standalone for Steam 2.07.01. Maintained by sreerajjay (SrJ). Original concept by dukusmaximus.

Start on the ground. Press Space or Xbox X, release and press it again within 900 ms while airborne. The default InputDoubleJump mode checks native ground contact, including at the apex. Axiom use, landing before delivery, a character change or losing focus can cancel the sequence.

## Build

Use the [full repository and Windows toolchain](../../BUILD.md). From this folder, Build.cmd builds the ASI. Run Test.cmd afterward to exercise the input, movement and delivery cases. The output is `release/SuperJump_DoubleJump.asi`.

[Source](source/) · [Tests](tests/) · [Changes](CHANGELOG.md) · [Configuration example](SuperJump_DoubleJump.ini.example)

## Configuration

Use only one Super Jump variant. Keep `SuperJump_DoubleJump.ini` beside `SuperJump_DoubleJump.asi`. The example starts at BoostY=40.0. Save and wait one second before starting a new jump.

The example uses five boost frames. Change BoostY for vertical strength. Input diagnostics and simulated crouch are off in the example.
