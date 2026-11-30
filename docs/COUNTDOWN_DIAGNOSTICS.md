# Reset and countdown Quit — preview6

The owner reports preview5 freezing on the current fight when resetting, before
another countdown appears. Preview6 restores the direct retry call used in the
owner's working preview3, while retaining the separate countdown-Quit correction
and support for 2–8 fighters.

## Reset regression and test correction

Preview4/5 routed the shortcut through the game's pause-menu Retry event. That
queues OperatorHUDDone before RetryPreparations. Its native update waits while
the operator UI remains unfinished. A shortcut in a running fight does not carry
the completed pause-menu result assumed by that path.

The previous replay forced OperatorHUDDone to complete. It therefore could not
catch this wait. The revised private replay executes the real 13.0.3 controller
and UI-status helper with the UI still busy. Preview5 now fails:

```text
AssertionError: reset stalled waiting for pause-menu completion before RetryPreparations
```

Preview6 calls the validated direct native retry method (vtable[5]), as preview3
did. It reaches RetryPreparations without that UI precondition. Normal game pause
menu events still pass through the original handler. The shortcut does not inject
pause-menu events or add an initial operator cleanup wait.

This is a native wait-condition test consistent with the reported timing, not a
full reproduction of Eden's visible freeze. The UI busy/completed values, most
phase effects, asynchronous completion, SDK and rendering remain modeled.

## Retained countdown-Quit correction

The direct retry queues RetryPreparations, WaitForSyncWhenBeginning, SetupCamera,
AppearanceProduction and Melee. The native pause-menu Quit handler appends its
exit sequence without removing an unconsumed retry tail. With Melee still queued,
the native queue processor can enter it before exit cleanup.

The correction requires a previous mod retry in the current validated scene,
the known native Quit event and an eligible local 2–8 fighter match. After memory,
deque and identity checks it discards only an exact remaining suffix of those
five states. The original Quit handler then queues its normal exit sequence.
Allocated storage and the deque head are retained; only its element count changes.

The private replay confirms Quit first enters OperatorHUDDone. It now runs that
real controller/helper with a completed UI result, including its disconnect/sync
child state, then advances through ApplyParameters, Result,
WaitForSyncWhenEnding, FadeOutWhenEnding and Exit. Four retry phases and the
empty-queue case after Melee starts pass. The standard guard regression also
covers five suffixes, a block boundary, unrelated events, unsupported matches,
invalid memory and unexpected queue data.

See [validation details](VALIDATION.md) and [the private replay command](DEVELOPMENT.md).

## One short live check

1. Stop Smash and install preview6, replacing `libcpu_rematch.nro`. Keep one copy.
2. Start a CPU match, wait for GO and press L + R + Y
   (Xbox LB + RB + X with the tested mapping).
3. First check that reset reaches the next countdown. If it freezes here, stop;
   do not repeat the same test.
4. If reset works, pause during the new countdown and choose Quit once.

If either step fails, stop emulation and attach the current `log/eden_log.txt`
before another launch overwrites it. A new executable dump is unnecessary.

## Diagnostic markers

Startup identifies `0.6.0-preview6 CANDIDATE`. A reset reports:

```text
[CPU-REMATCH-DIAG-v06-preview6] Restart requested: direct retry; no pause-menu completion required.
```

Successful Quit queue correction reports `Quit discarded pending retry states`.
The bounded trace uses `[CPU-REMATCH-QUIT-TRACE-preview6]` and includes the active
sequencer state and pending counts. Standard records are capped at 512 and trace
records at 2,048 per launch.

## Earlier findings

Preview2/3 logs showed continuing frame/helper returns after early Quit, with the
same active battle. Restoring the skipped update in preview3 did not fix that
softlock. Preview4 added native pause-menu retry cleanup; preview5 retained it
and added the separate Quit queue correction. The owner then reported preview5's
reset regression. Its replay coverage was insufficient because it forced cleanup
completion, as recorded above.

User logs, game executables and disassemblies are not included in the repository
or ZIP.
