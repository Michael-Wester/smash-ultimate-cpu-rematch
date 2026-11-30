# Countdown Quit correction — preview5

After a mod restart, Pause → Quit during the new 3–2–1 countdown can leave Smash
frozen while Eden stays open. Another rematch recovers it; the owner reports
that quitting after GO works. Preview3 was tested and still has this issue.
Preview5 retains preview4's native retry cleanup and support for 2–8 fighters.

## What the executable revealed

The owner supplied a private 13.0.3 executable. Preview4's native retry event
starts with OperatorHUDDone cleanup, followed by these five states:

1. RetryPreparations
2. WaitForSyncWhenBeginning
3. SetupCamera
4. AppearanceProduction
5. Melee

The native pause-menu Quit handler appends its exit sequence to this queue.
If Melee is still pending, the native queue processor enters it before exit
cleanup. In a replay, both preview3 and preview4 do this and fail the assertion:

```text
Pending before Quit: ['Melee'] -> native phase: Melee
AssertionError: countdown Quit re-entered a battle phase before exit cleanup
```

Preview5 discards an exact remaining suffix of the retry sequence before passing
Quit to the original handler. The native replay then produces:

```text
Pending before Quit: ['Melee'] -> native phase: OperatorHUDDone
```

It subsequently reaches ApplyParameters, Result, WaitForSyncWhenEnding,
FadeOutWhenEnding and Exit. Four retry phases and the empty-queue case after
Melee starts pass. The compiled-NRO guard test also covers all five suffixes,
block boundaries and rejected inputs/layouts.

The correction requires a previous mod retry in the current validated scene,
the known native Quit event and an eligible local match of 2–8 fighters. It checks the dispatcher
fingerprint, mapped memory, deque bounds and state identities. It retains the
allocated deque storage and head, and changes only its pending-element count.
Unknown queues, other events and unsupported matches pass to the original handler.
If the dispatcher signature differs, the Quit hook stays disabled and the prior
native-retry/layout-check/fallback behavior remains available.

The replay executes native retry/dispatch/queue code, with SDK calls, phase
callbacks, asynchronous completion and UI confirmation modeled. It establishes
a native queue defect consistent with this report. It does not reproduce the
entire visible freeze or prove which phase is active in the live 3–2–1. A live
check is still needed. See [validation details](VALIDATION.md) and
[the optional replay command](DEVELOPMENT.md).

## One live check

1. Stop Smash and install the preview5 ZIP, replacing `libcpu_rematch.nro`.
   Keep only one copy of the plugin.
2. Start a CPU match, wait for GO and restart once with L + R + Y
   (Xbox LB + RB + X with the tested mapping).
3. During the new countdown, pause and choose Quit.
4. Check whether the game returns normally. One attempt is enough.

If it still freezes, use the shortcut once to recover, stop emulation and attach
Eden's current `log/eden_log.txt` before launching another game. If recovery does
not work, stop emulation. A new game-code dump is unnecessary.

## Diagnostic markers

Startup identifies `0.6.0-preview5 CANDIDATE`. The new event-time diagnostics
record the native pause event, current and last retry scenes, active state and
pending count. A successful correction logs:

```text
[CPU-REMATCH-DIAG-v06-preview5] Quit discarded pending retry states=0x...
```

Unexpected state identities are logged without changing that queue. Retained
bounded callback tracing uses `[CPU-REMATCH-QUIT-TRACE-preview5]`. Standard records
are capped at 512 and trace records at 2,048 per launch.

## Earlier findings

Preview2 and preview3 logs show frame/helper calls returning and heartbeats
continuing after Quit input, with the same local battle, two fighters,
results=false and ready=true. This ruled out a blocked frame callback. Preview3
restored a skipped update on restart frames; that lifecycle correction passed
its regression but did not resolve the live issue.

User logs and game dumps remain private and are not included in the repository
or install ZIP.
