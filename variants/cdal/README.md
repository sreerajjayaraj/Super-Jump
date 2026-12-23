# Super Jump CDAL build guide

[Steam 2.07.03 results](VERIFICATION-4090.md) cover Double Jump 7, Keypress 7 and Third Palm 4. The [previous record](VERIFICATION.md) covers Steam 2.07.01.

Build one project from its own folder or use this directory to build all three. The shared code handles host checks, player identity, movement eligibility, foreground input and public CDAL bindings. Each project owns its trigger, resource version, settings template and tests.

| Project | CMake target | Distinct CDAL IDs |
| --- | --- | ---: |
| [Double Jump](../double-jump/cdal/) | DoubleJump | 64 |
| [Keypress](../keypress/cdal/) | Keypress | 64 |
| [Third Palm](../third-palm/cdal/) | ThirdPalm | 75 |

## Dependencies

Use a Visual Studio x64 developer command prompt on Windows. Install the Desktop development with C++ workload, MASM, Windows SDK, CMake 3.24 or later and Ninja. The [release record](VERIFICATION-4090.md) pins the tested toolchain and hashes. Obtain the [official CDAL SDK](https://github.com/cdal-dev/CDAL/releases) separately. Set CDAL_SDK to its root or pass -DCDAL to CMake. The build reads include/cdal and lib/cdal.lib. It never downloads dependencies.

## Build all three

Run from the repository root. Replace the example directory with your SDK root. Keep build outputs separate from the game.

```bat
set "CDAL_SDK=C:\dev\CDAL-SDK"
cmake -S variants/cdal -B build/cdal -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/cdal
ctest --test-dir build/cdal --output-on-failure
```

The default test configuration runs 31 checks without a game installation, including synthetic input, movement, action and delivery cases. Tests load the separate CDAL runtime from the build folder. Supply -DSJ_RUNTIME with the full path to official cdal.dll if your SDK does not have it in lib. Omit -DBUILD_TESTING=ON for a plugin-only build. Each target produces a matching ASI, clean INI and modinfo.json in its own subfolder.

From PowerShell at the repository root, run `.\variants\cdal\Verify-Builds.ps1` to compare aggregate output filenames, versions and SHA-256 hashes with the [reference releases](cdal-releases.json). Supply `-BuildDir build/full` for the full test build. Exact binary hashes depend on the [recorded inputs](VERIFICATION-4090.md).

## Full offline suite

To include the optional provider check, add the CMake option -DSJ_ANGELS with the full path to your local AngelsAndDemonsMenu.asi. The reference run used 5.1.12.

The 55-test suite adds checks against a local Steam executable, the corresponding CDAL database and isolated fixture catalogs. The executable is mapped as data. Tests run in their own processes without launching the game. The example paths are placeholders. Use a new fixture output directory on each run. The fixture generator needs Python and the SDK's cdal_tools module. Set GAME_VERSION to the four-part executable file version. The default CMake value remains 1.0.0.4014 for the original tests. The optional check_ids.py command requires pefile and takes a variant's features.json as its last argument.

```bat
set "PYTHONPATH=%CDAL_SDK%\python"
set "GAME_BIN=C:\Games\Crimson Desert\bin64"
set "GAME_DATA=%GAME_BIN%\CDAL"
set "GAME_VERSION=1.0.0.4090"
python -B variants\cdal\tests\check_ids.py "%GAME_BIN%\CrimsonDesert.exe" "%GAME_DATA%\cdal-%GAME_VERSION%.cdal" variants\double-jump\cdal\features.json
python -B variants\cdal\tests\make_fixtures.py "%GAME_DATA%\cdal-%GAME_VERSION%.cdal" build\fixtures
cmake -S variants/cdal -B build/full -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON ^
  "-DSJ_GAME_VERSION=%GAME_VERSION%" "-DSJ_RUNTIME=%GAME_BIN%\cdal.dll" ^
  "-DSJ_GAME=%GAME_BIN%\CrimsonDesert.exe" "-DSJ_DATA=%GAME_DATA%" "-DSJ_FIXTURES=%CD%\build\fixtures"
cmake --build build/full
ctest --test-dir build/full --output-on-failure
```

To include the installed movement-provider check, also pass -DSJ_ANGELS with the full path to the compatible AngelsAndDemonsMenu.asi. The fixture suite checks missing entries, incorrect kinds, mismatched sites and fields, and a movement-only database. Keep test fixtures outside the game and never distribute them.

## Installation and updates

Use one variant at a time across CDAL and standalone editions. Use a compatible x64 ASI loader and the official CDAL runtime with matching game data. The Steam 2.07.01 data needs the [Super Jump additions](https://github.com/cdal-dev/CDAL/issues/32). Keep the ASI and its matching INI together in bin64. DMM can preserve existing INIs. Back up custom settings before updating.

After a game update refresh the CDAL data and review CDAL/hooks.log under bin64. Missing IDs, an unverified movement provider or changed native behavior can keep a feature inactive. Public ID enrollment does not guarantee compatibility with every later patch.

[Release verification](VERIFICATION-4090.md) · [Notices](NOTICES.md) · [Nexus page](https://www.nexusmods.com/crimsondesert/mods/3041)
