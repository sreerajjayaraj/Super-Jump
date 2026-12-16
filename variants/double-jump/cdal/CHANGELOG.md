# Super Jump Double Jump CDAL Preview 6

1.5.98.9-cdal-preview6 | 16 December 2026 | Crimson Desert 2.07.01

- Uses native ground contact for the second press, including when vertical speed is near zero or its sample is stale.
- Waits for recognized movement providers within the configured startup window.
- Retries busy motion callbacks and records the applied frame count for each request. A landing or loss of eligibility can end a request early.

The controller test completed five boosts with all 25 requested frames. Keyboard input and a second press at exactly zero vertical speed still need live confirmation. The contact check at the top of a jump has offline test coverage.
