# Third Palm 2.07.01.05rc1

Follow the [toolchain instructions](../../BUILD.md). In this folder run Build.cmd. The script configures Ninja for x64 Release, builds the plugin and fixtures, then runs CTest. The output is build/SuperJump_ThirdPalm.asi. The local reference/P26 tree supplies the native contracts and static dependencies. The plugin entry point is in [src/Runtime.cpp](src/Runtime.cpp).

To repeat startup recovery eight times or inspect the compiled opening records, run the following from this folder. The Python check uses the pefile package.

```bat
ctest --test-dir build -R "^startup-image-recovery$" --repeat until-fail:8 --output-on-failure
python -B tools\verify_packaged_openings.py build\SuperJump_ThirdPalm.asi
```

The fixtures test synthetic playback and cancellation. For gameplay verification, use a fresh jump for each character, try again in powered flight and retest after landing. Check the request ID and applied count in the log and confirm the visible jump height separately.
