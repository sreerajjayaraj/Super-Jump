# Building the standalone variants

For the three CDAL preview projects, use the [CDAL build and test guide](variants/cdal/README.md).

Use Windows x64 with Visual Studio 2026, the Desktop development with C++ workload, MASM, Windows SDK, CMake 3.28 or later and Ninja. Double Jump and Keypress also use Node.js to verify the linked TLS directory. Python with pefile is optional for the separate Third Palm opening check.

Clone the repository into a short path. Open an **x64 Native Tools Command Prompt** and run the commands below from the repository root. Run just the pair you need for Double Jump or Keypress. Third Palm runs its nine CTest cases as part of its build.

```bat
variants\double-jump\Build.cmd
variants\double-jump\Test.cmd

variants\keypress\Build.cmd
variants\keypress\Test.cmd

variants\third-palm\Build.cmd
```

These commands work offline. They write to ignored build and release folders. Run the two classic builds sequentially because they share the dependency build directory. Tests use fixtures and local settings copies. They do not require a running game.

| Output under variants | CRT | Configuration example |
| --- | --- | --- |
| double-jump/release/SuperJump_DoubleJump.asi | /MD | [Double Jump](variants/double-jump/SuperJump_DoubleJump.ini.example) |
| keypress/release/SuperJump_Keypress.asi | /MD | [Keypress](variants/keypress/SuperJump_Keypress.ini.example) |
| third-palm/build/SuperJump_ThirdPalm.asi | /MT | [Third Palm](variants/third-palm/SuperJump_ThirdPalm.ini.example) |

For a manual installation, use one ASI and the matching example beside CrimsonDesert.exe in bin64. Remove only the .example suffix from the copy. Preserve your existing INI when upgrading. The /MD builds use the Visual C++ x64 v14 runtime.

## Reproduction

The reference builds used Visual Studio 2026 Community, MSVC 19.52.37032 (14.52.37025), Windows SDK 10.0.26100.0, the C++23-capable toolset and Release linking with /Brepro. A different toolchain can change the bytes. The test target was the Steam executable 1.0.0.4014, game version 2.07.01.

Run the following in PowerShell after building all three to compare with the ASIs in the standalone ZIPs.

```powershell
.\Verify-Builds.ps1
```

[Release identities](standalone-releases.json) records the expected ASI and ZIP SHA-256 digests and the SHA-256 of the original build input manifest. [Source checksums](checksums.sha512) cover the current variant sources, notices, examples and build files, excluding historical snapshots. Use a checkout that preserves the repository's attributes.

## Shared code

Double Jump and Keypress use [shared movement code](variants/shared/). All builds compile the pinned [SafetyHook, Zydis and Zycore sources](variants/third-palm/reference/P26/deps/) statically. CMake uses the local trees. [Classic notices](variants/licenses_and_third_party.txt) and [Third Palm notices](variants/third-palm/licenses_and_third_party.txt) record the revisions, local changes and upstream licenses.

The current native layouts are checked in. A game installation, private action charts, external mods and any CDAL data are unnecessary for these builds. Live behavior with other mods still depends on the installed versions and active action charts.
