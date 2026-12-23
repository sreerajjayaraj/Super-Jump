# Super Jump CDAL previews for Steam 2.07.03

All 55 offline tests passed on each catalog. Clean x64 Release builds produced identical ASIs. Live gameplay on this game version is pending.

| Edition | Version | Public IDs | ASI SHA-256 |
| --- | --- | ---: | --- |
| Double Jump | 1.5.98.10-cdal-preview7 | 64 | `0551a4a22fbd85296f2d74bd212f29bb4a602ee63601d2306ca84053f906c4b5` |
| Keypress | 1.5.99.10-cdal-preview7 | 64 | `c5242afd1b57ed53b2fd284997db02ea47d40f2f5cb90922a8df2b303a0aa4ca` |
| Third Palm | 2.07.03.08-cdal-preview4 | 75 | `32d7f9335437a86a5738fb33dfdcbc59f3f12edf7560176e9f2655d388548c85` |

## What changed

- All three plugins validate one coherent movement profile, including the branch continuation, player UID reader and writer, contact frame and solve path. The game moved a constant from the writer to the reader. The arithmetic and field checks remain in place. The build accepts the original profile separately.
- Third Palm validates both action calls, the source of the success value and the record decoder before registering its second callback. Kliff needs a third accepted downward Aerial Force Palm in the same sequence. Damiane and Oongka keep their double jump trigger.
- The optional Angels and Demons test now verifies the installed 5.1.12 provider by its five unique instruction sequences. Fixed positions in the old 5.1.9 fixture caused a separate failure. Live hook order and interaction with other mods still need gameplay testing.

The [earlier 4090 run](https://github.com/sreerajjayaraj/Super-Jump/blob/8a4d0ed6314cb48dec6e0d8c6a0e4f57a1f1d2eb/variants/cdal/VERIFICATION-4090.md) passed 43/55. The corrected checks cover stock startup, 59 native instruction ranges, invalid inputs, callback removal, activity and boost delivery in test contexts. The prior 4014 profile retains its 59 original digests. Archived bytes were available for 56 of them. There was no new full 4014 run.

## Reproduce the result

Follow the [build guide](README.md#full-offline-suite). Use MSVC 19.52.37032 x64, Windows SDK 10.0.26100.0, CMake 4.3.1-msvc1, Ninja 1.13.2 and [CDAL SDK 0.9.1](https://github.com/cdal-dev/CDAL/releases/tag/v0.9.1) with the [pinned inputs](sdk-inputs.sha512). Compare the outputs with [the current manifest](cdal-releases.json). The [previous manifest](https://github.com/sreerajjayaraj/Super-Jump/blob/8a4d0ed6314cb48dec6e0d8c6a0e4f57a1f1d2eb/variants/cdal/cdal-releases.json) records the earlier distribution ZIPs. No new Nexus ZIPs are part of this source update.

## Live test

Enable one edition per session. Test a fresh keyboard and controller activation, changing focus and switching characters. Check the number of delivered boost frames and the actual jump height. For Third Palm compare two accepted downward actions against three in the same jump. Treat the older [gameplay report](VERIFICATION.md) as historical.

All ID lists still match the published registrations. Native instructions can change independently of their locations, so a future update can still require a new ASI.

## Verification inputs on 23 December 2026

The installed catalog and the [December 22 data release](https://github.com/cdal-dev/CDAL/releases/tag/data-1.0.0.4090) gave the same results for this source. Both catalogs match the executable timestamp and image size. Tests ran in isolated processes with private data directories. No game session was launched.

| Input | SHA-256 |
| --- | --- |
| Steam CrimsonDesert.exe 1.0.0.4090 | `0b51531ccd56e3699c6aee3101171ca3379a506ed5857308c35d35fb7859fe1e` |
| CDAL runtime 0.10.0 | `b9feb3c899110b9e6b9fbd7b2c0d1a3711bc24849c5b6f33aec740742440a127` |
| Installed 4090 catalog | `760d0df85d68f3e8206fce1ad16ccd80fc87d4a146b8a1d1c1cddfc053a75764` |
| December 22 catalog | `7f0710d3a6a3675a4828a9e3c23abc8796681dea4d5d175b2074652ba156209c` |

[Enrollment reference](https://github.com/cdal-dev/CDAL/tree/f488533e8ac6485386403a5ba81ead80e391cd68/db/mods). The ID check reads the published feature names and symbols. The mapped tests also check the game's instructions and the relationships between them.
