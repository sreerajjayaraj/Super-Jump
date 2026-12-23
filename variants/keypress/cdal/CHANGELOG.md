# Super Jump Keypress CDAL Preview 7

1.5.99.10-cdal-preview7 | 23 December 2026 | Crimson Desert 2.07.03

- Checks the new movement, actor identity and contact instructions as one profile.
- Retains the previous trigger, foreground checks and INI keys. [Offline results](../../cdal/VERIFICATION-4090.md) cover the new preview. Gameplay is pending.

## Super Jump Keypress CDAL Preview 6

1.5.99.9-cdal-preview6 | 16 December 2026 | Crimson Desert 2.07.01

- Waits for recognized movement providers using the configured startup window.
- Reads only its own INI and requires a fresh shortcut after focus or context changes.
- Checks for stationary movement and retries busy motion callbacks without spending a boost frame.

Three keyboard and three controller activations completed with all 30 requested frames. Busy callbacks delayed some keyboard writes. Movement, an open menu or an active interaction can suppress the shortcut.
