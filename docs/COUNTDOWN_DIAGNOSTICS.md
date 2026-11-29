# Countdown Quit diagnostic — preview2

This build is for the reported freeze after restarting a match with the mod and
then choosing Pause → Quit during the new 3–2–1 countdown. Smash freezes while
Eden remains open, and pressing the rematch shortcut again reportedly recovers it.
Preview2 records both blocked calls and a still-running game loop; it is not a
confirmed fix.

## One diagnostic session

1. Stop Smash and replace the plugin using the preview2 ZIP. Keep only one
   `libcpu_rematch.nro`.
2. Start a simple local match against one CPU, wait for GO, then use L + R + Y
   (Xbox LB + RB + X with the tested mapping) to restart once.
3. During the new countdown, pause and choose Quit, as in the reported failure.
4. If Smash freezes, wait about five seconds, then press the rematch shortcut
   once to recover it. Report whether recovery worked.
5. Use Eden's Stop Emulation command and leave Eden open. Copy the current `log/eden_log.txt` from Eden's data folder and attach it to the
   investigation before starting another game. File → Open Eden Folder finds it.

If the freeze does not occur, report that and send the same log. Do not repeat
the test several times in one session: one result is enough for the next step.

## What the build records

Standard startup and rematch records identify `0.6.0-preview2 DIAGNOSTIC`.
Additional records in Eden's log begin with:

```text
[CPU-REMATCH-QUIT-TRACE-preview2] frame=0x...
```

The probe watches Plus, L + R + A, and A after Plus after a successful restart.
These indicate menu/quit input intent, not a claim that the game is paused.
Connected controllers are tracked separately. The probe adds a read-only HID
snapshot before game helpers so Quit input can be recorded even if a helper blocks.

For a short window around those events it writes entry/return markers for mode
and participant helpers, the original game-frame call, and native filesystem
logging calls. Markers use OutputDebugString directly, bypassing the filesystem
being diagnosed. After Quit input, a heartbeat is recorded after every 60 completed game-frame
callbacks, for up to 600 callbacks. It includes cached mode, fighter-count, ready,
results and scene values already read by the normal hook. Skipped fighter checks
are represented by all-one values. A later restart is marked separately. The
entire launch is capped at 2,048 probe records.

A final entry marker without its matching return narrows the location to inspect.
A trace that ends normally or exhausts its short window does not establish a cause.
The marker frame number helps separate adjacent frames and input windows.

## Automated checks and limits

The actual compiled NRO was tested with controlled mock stalls in three places:
the original game-frame call, the fighter-count helper and native log writing.
Each leaves the expected last marker, and probe records do not enter the native
log file. A separate scenario verifies continuing callbacks and a later restart
after Quit input; it does not simulate the real game's softlock. Host tests cover input edges, independent controllers, disconnection,
quiet windows and the record cap.

These tests validate instrumentation. They do not reproduce the real game's
pause-menu Quit operation, identify its blocked thread or prove the freeze fixed.
The restart gate and retry call remain as in preview1.
