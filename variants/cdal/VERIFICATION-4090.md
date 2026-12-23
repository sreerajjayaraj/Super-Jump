# Super Jump CDAL checks on Steam 1.0.0.4090

**All three existing previews stop before movement activation.** Release builds of Double Jump Preview 6, Keypress Preview 6 and Third Palm Preview 3 reproduce the [December 16 binaries](VERIFICATION.md) byte for byte.

| Check | Double Jump | Keypress | Third Palm |
| --- | --- | --- | --- |
| Public IDs available | 64/64 | 64/64 | 75/75 |
| Motion instruction owner | Passed | Passed | Passed |
| Motion instruction bytes | Failed | Failed | Failed |
| Actor and traversal checks | Failed | Failed | Failed |
| Palm call relationships | N/A | N/A | Passed |
| Palm action profile | N/A | N/A | Failed |

The first shared mismatch is the 19-byte range five bytes after the motion branch. The owner still matches. Each failed binding leaves both features inactive. Additional diagnostics in [MappedValidation.cpp](tests/MappedValidation.cpp) check actor, traversal and Palm requirements even after that refusal. Changing the motion digest alone would leave other checks unresolved.

The 31 base tests passed without an external movement provider. With the stock game and the optional provider check, 43 of 55 tests passed against each database. Eleven failures cover the mapped bindings and hook tests. The remaining failure comes from the Angels and Demons 5.1.9 fixture applied to a 5.1.12 image. The stock image reproduces the binding failure independently of that fixture. These results do not establish live compatibility with Angels and Demons.

Use the [build guide](README.md) to reproduce the tests. No plugin behavior, preview number or release artifact changed.

## Verification inputs on 23 December 2026

The installed catalog and the [December 22 data release](https://github.com/cdal-dev/CDAL/releases/tag/data-1.0.0.4090) gave the same results for this source. Both catalogs match the executable timestamp and image size. Tests ran in isolated processes with private data directories. No game session was launched.

| Input | SHA-256 |
| --- | --- |
| Steam CrimsonDesert.exe 1.0.0.4090 | `0b51531ccd56e3699c6aee3101171ca3379a506ed5857308c35d35fb7859fe1e` |
| CDAL runtime 0.10.0 | `b9feb3c899110b9e6b9fbd7b2c0d1a3711bc24849c5b6f33aec740742440a127` |
| Installed 4090 catalog | `760d0df85d68f3e8206fce1ad16ccd80fc87d4a146b8a1d1c1cddfc053a75764` |
| December 22 catalog | `7f0710d3a6a3675a4828a9e3c23abc8796681dea4d5d175b2074652ba156209c` |

[Enrollment reference](https://github.com/cdal-dev/CDAL/tree/f488533e8ac6485386403a5ba81ead80e391cd68/db/mods). The ID check reads the published feature names and symbols. The mapped tests also check the game's instructions and the relationships between them.
