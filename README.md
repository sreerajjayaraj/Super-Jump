# Super Jump for Crimson Desert

Three standalone Windows x64 plugins for **Steam 2.07.01**. Use one at a time. Each builds without CDAL or BSX. The original concept is by dukusmaximus. Maintained by sreerajjay (SrJ).

| Source | Version | Default trigger |
| --- | --- | --- |
| [Double Jump](variants/double-jump/) | 1.5.98.4 (d51) | Press jump twice within 0.9 seconds, starting on the ground. |
| [Keypress](variants/keypress/) | 1.5.99.4 (k39) | Stand still. Hold Shift + C and press Space, or hold LB + A for 1.5 seconds. |
| [Third Palm](variants/third-palm/) | 2.07.01.05rc1 | Kliff uses three downward aerial Force Palms after jumping. Damiane and Oongka use a double jump. |

For the installable files, see [Super Jump (Updated) on Nexus Mods](https://www.nexusmods.com/crimsondesert/mods/3041). This repository provides source, build scripts and clean configuration examples. A compatible x64 ASI loader is required to play.

## Build and verify

Clone the complete repository into a short local path on Windows. The variants share pinned dependencies. See the [build guide and reference hashes](BUILD.md) and [changelog](CHANGELOG.md). The three builds have passed offline tests. In-game testing of these revisions is pending.

The plugins check the host and native movement state before applying a boost. Powered flight and invalid gameplay contexts cancel pending boosts. Double Jump and Keypress read configured controls while the game is in the foreground. Third Palm follows successful native actions.

## Previous versions

[Third Palm P22 for SJ_ThirdPalmv205](https://github.com/sreerajjayaraj/Super-Jump/tree/c9ee07bc92b24465714f33499a5ea5281a1e2ea9/variants/third-palm) · [Third Palm 2.05.01.05rc1](variants/third-palm-2.05.01.05rc1/) · [Earlier Super Jump](source/SuperJump/)
