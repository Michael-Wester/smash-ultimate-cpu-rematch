# Countdown Quit candidate — preview3

The reported issue is a recoverable softlock after restarting with the mod and
choosing Pause → Quit during the new 3–2–1 countdown. A second rematch recovers it.

Preview2's live trace shows instrumented game-frame/helper calls returning and
ongoing frame heartbeats while the game remains in a two-fighter battle. A later
Quit reaches results mode. This narrows the issue to a game-state transition;
it does not identify the exact native cause.

## What preview3 changes

The hook previously returned immediately after a successful retry request,
skipping the game's normal update on that frame. Preview3 calls the original
game update exactly once on that frame, as on other frames. It retains the same
retry target, arguments, version guards, match restrictions and pointer checks.

The compiled-NRO lifecycle regression fails on preview2 and passes on preview3.
The test covers normal frames, first and later restarts, unsupported modes and
failed retry validation. It tests the hook's call-through contract, not the real
game's countdown Quit transition. The softlock fix still needs live verification.

## One verification session

1. Stop Smash and install the preview3 ZIP, replacing the existing plugin. Keep
   only one `libcpu_rematch.nro`.
2. Start a simple CPU match, wait for GO and restart once using L + R + Y
   (Xbox LB + RB + X with the tested mapping).
3. During the new countdown, pause and choose Quit.
4. Report whether the game exits normally.
5. If it still freezes, wait about five seconds and press the rematch shortcut
   once to recover. Stop emulation, leave Eden open and attach the current
   `log/eden_log.txt` before starting another game.

One attempt is enough for the next step. A log is needed if the issue persists;
there is no need for another diagnostic-only build first.

## Retained tracing

Startup identifies `0.6.0-preview3 CANDIDATE`. Additional records begin with:

```text
[CPU-REMATCH-QUIT-TRACE-preview3] frame=0x...
```

After a restart, Plus and quit-intent input arm short entry/return trace windows.
The probe observes a read-only HID snapshot before game helpers and writes
directly to emulator debug output, independently of native filesystem logging.
Plus/A input indicates intent, not a measurement of the actual pause menu.

After Quit input, heartbeats are recorded after every 60 completed game-frame
callbacks, for up to 600 callbacks. They contain cached mode, fighter count,
ready/results flags and scene values; skipped checks use all-one sentinels.
A later restart is marked separately. Output is capped at 2,048 probe records.

Tests validate these markers using controlled mock stalls, continuing callbacks
and a later restart. Those simulated tests do not reproduce Smash's real softlock.
