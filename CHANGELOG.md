# Super Jump changelog

## 2026-12-16 • Steam 2.07.01 standalone

- [Double Jump 1.5.98.4](variants/double-jump/CHANGELOG.md) tracks ground contact through ascent, apex and descent. The dedicated filenames are SuperJump_DoubleJump.asi and SuperJump_DoubleJump.ini.
- [Keypress 1.5.99.4](variants/keypress/CHANGELOG.md) requires a fresh unblocked movement sample following Axiom use.
- Both classic variants preserve a valid first press during brief sampler contention and allow up to 45 seconds by default for movement providers to become ready.
- [Third Palm 2.07.01.05rc1](variants/third-palm/CHANGELOG.md) records completed boost writes per request and tolerates brief movement contention. It recognizes the tested True Double-Jump and Age of Magic layouts.

## SuperJump v1.5.21 / Crimson Desert 1.0.0.1855 delta-r4

- Restored SuperJump trigger behavior after the game update changed the jump delta hook path.
- Updated the hook path to the 1.0.0.1855 delta site.
- Fixed the r3 startup stall by using the absolute-hook cave allocation path immediately when chain mode is unavailable.
- Confirmed in-game by user playtest: SuperJump trigger works again.
- Kept the existing INI-driven behavior and compatibility expectations intact.
