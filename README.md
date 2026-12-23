# Super Jump for Crimson Desert

Super Jump has three triggers, each available as a standalone plugin or a CDAL preview for **Steam 2.07.01** on Windows x64. Enable only one Super Jump ASI at a time. Original concept by dukusmaximus. Maintained by sreerajjay (SrJ).

## CDAL previews

**[Steam 1.0.0.4090 checks](variants/cdal/VERIFICATION-4090.md)** found that the three previews below stop before movement activation.

Install the official CDAL runtime and matching game data. Each preview has its own settings file and uses the public CDAL database.

| Source | Version | Trigger |
| --- | --- | --- |
| [Double Jump](variants/double-jump/cdal/) | 1.5.98.9-cdal-preview6 | Start on the ground and press Jump again in the air. |
| [Keypress](variants/keypress/cdal/) | 1.5.99.9-cdal-preview6 | Stand still and hold Shift+C, then tap Space, or hold LB+A for 1.5 seconds. |
| [Third Palm](variants/third-palm/cdal/) | 2.07.01.07-cdal-preview3 | Kliff uses the third downward Aerial Force Palm. Damiane and Oongka use double jump. |

[CDAL build guide and tests](variants/cdal/) | [Verified hashes and gameplay coverage](variants/cdal/VERIFICATION.md)

## Standalone editions

These three builds work without CDAL or BSX.

| Source | Version | Default trigger |
| --- | --- | --- |
| [Double Jump](variants/double-jump/) | 1.5.98.4 (d51) | Press jump twice within 0.9 seconds, starting on the ground. |
| [Keypress](variants/keypress/) | 1.5.99.4 (k39) | Stand still. Hold Shift + C and press Space, or hold LB + A for 1.5 seconds. |
| [Third Palm](variants/third-palm/) | 2.07.01.05rc1 | Kliff uses three downward aerial Force Palms after jumping. Damiane and Oongka use a double jump. |

For the installable files, see [Super Jump (Updated) on Nexus Mods](https://www.nexusmods.com/crimsondesert/mods/3041). This repository provides source, build scripts and clean configuration examples. A compatible x64 ASI loader is required to play.

## Build and verify the standalone editions

Clone the complete repository into a short local path on Windows. The variants share pinned dependencies. See the [build guide and reference hashes](BUILD.md) and [changelog](CHANGELOG.md). The three builds have passed offline tests. In-game testing of these revisions is pending.

The plugins check the host and native movement state before applying a boost. Powered flight and invalid gameplay contexts cancel pending boosts. Double Jump and Keypress read configured controls while the game is in the foreground. Third Palm follows successful native actions.

## Previous versions

[Third Palm P22 for SJ_ThirdPalmv205](https://github.com/sreerajjayaraj/Super-Jump/tree/c9ee07bc92b24465714f33499a5ea5281a1e2ea9/variants/third-palm) · [Third Palm 2.05.01.05rc1](variants/third-palm-2.05.01.05rc1/) · [Earlier Super Jump](source/SuperJump/)
