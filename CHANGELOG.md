# Changelog

## 0.6.0-preview6 — 2026-11-30

- Subsequent live result: reset still freezes the current fight before another
  countdown. Do not recommend preview6; restoring the retry call was insufficient.
- Restore the validated direct retry call used in preview3. The pause-menu retry
  event introduced in preview4/5 could wait for UI completion during a running
  match; the owner reports preview5 freezing before a new countdown appears.
- Keep the separate native Quit queue correction and 2–8 fighter support.
- Strengthen the private native replay: leave pause UI unfinished during reset
  and execute the real OperatorHUDDone update/helper. Preview5 now fails with
  `reset stalled waiting for pause-menu completion before RetryPreparations`.
- After a confirmed Quit, execute that native cleanup with a completed UI result,
  including its disconnect/sync child state, before advancing through exit states.
- The prior replay forced cleanup completion and could not catch the reset stall.
  Preview6 passes the revised replay, but the live reset failure remains unresolved.

## 0.6.0-preview5 — 2026-11-30

- Correct the order of native Quit transitions after a mod rematch: discard an
  exact remaining suffix of the rematch startup sequence before native Quit
  appends exit states. Previously a queued battle state could run ahead of Quit.
- Scope the change to the verified native Quit event, the current mod-restarted
  scene and eligible local 2–8 fighter matches. Validate the dispatcher signature, deque
  layout, memory permissions and each pending state before changing the count.
- Add a compiled-NRO guard regression and an optional replay using a privately
  supplied 13.0.3 executable. Preview3 fails the replay; preview5 reaches the
  native exit sequence at four restart phases and after Melee starts.
- Retain bounded diagnostics with preview5 identifiers. A live Eden check remains
  necessary; the native replay models asynchronous completion and phase callbacks.

## 0.6.0-preview4 — 2026-11-30

- Candidate fix for the countdown Quit freeze. Restart by sending the battle
  sequencer the game's own retry event, which runs `StateOperatorHUDDone` before
  `StateRetryPreparations`. Earlier previews called the result-screen Retry
  action directly, which skips that teardown. Derived from the 13.0.3 executable.
- Clear pending sequencer commands and queued states first, as the game's own
  retry does, so rematches during GAME! keep working.
- Verify the sequencer vtable, both methods and the event-compare instructions;
  otherwise fall back to the preview3 call and log it.
- Support local matches of 2 to 8 fighters with at least one human. CPU-only,
  online and training matches remain blocked.
- Add the active sequencer state and queue counts to the bounded Quit trace.
- Live verification pending for the countdown Quit fix and for matches with
  more than two fighters.

## 0.6.0-preview3 — 2026-11-30

- Restore the original game update on the frame that requests a rematch.
- Add a compiled-NRO regression for once-per-frame call-through on normal,
  successful-retry, unsupported-mode and failed-validation paths.
- Retain bounded Quit/recovery tracing with a preview3 identifier.
- Live verification: the countdown Quit softlock still occurs. Restoring the
  skipped update did not resolve it; no confirmed fix is available.

## 0.6.0-preview2 — 2026-11-30

- Add temporary, bounded call-location markers for the countdown Quit freeze.
- Arm short trace windows on pause/quit input after restarting, using a read-only
  controller snapshot and emulator debug output independent of native file logging.
- Validate diagnostic markers using controlled game-frame, fighter-count and
  filesystem-write stalls in the compiled ARM plugin.
- Record cached state and continuing frame callbacks after Quit, and label a later
  restart, to investigate the reported shortcut recovery from the frozen screen.
- Retain preview1 rematch behavior. This is a diagnostic build, not a confirmed fix.

## 0.6.0-preview1 — 2026-11-30

- Allow local 1v1 rematches when both fighters are human.
- Keep human-versus-CPU support and reject CPU-only matches.
- Exercise the actual compiled NRO with two independent controllers, including
  Player 2 requests, split inputs, disconnected input and simultaneous presses.
- Retain all version, pointer and local-mode checks.
- Known issue: Pause → Quit during the restarted countdown can crash. The cause
  remains undiagnosed; this preview does not claim a fix.

## 0.5.0 — 2026-11-01

Initial repository release. Confirmed by the project owner on their Windows/Eden
setup with Smash Ultimate 13.0.3 for mid-match restarts and rematches during GAME!.

- Restart a regular local 1v1 CPU match using Switch L + R + Y.
- Keep the current match setup and skip character/stage selection.
- Check the exact game version and executable layout before installing hooks.
- Support relocated state pointers and vtables in read-only or writable module data.
- Use separate 8-byte mode output buffers and validate retry-chain memory.
- Prevent repeat activation while the shortcut is held.
- Include bounded diagnostics, a read-only retry preflight, source and build scripts.
- Include host regression tests and execution tests for the compiled AArch64 NRO.
