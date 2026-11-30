# Validation record — CPU Rematch

## 0.6.0-preview6 — direct reset restored, 2026-11-30

Subsequent live result: the owner reports the same reset freeze on preview6,
on the current fight before another countdown appears. The restored direct call
did not resolve it. The pause-menu UI wait is therefore not a sufficient
explanation for the current live regression. A current preview6 Eden log is
needed to verify the loaded build and locate the last completed native transition.
No new candidate is justified by the existing simulated results alone.

The owner reports preview5 freezing on the current fight when the reset shortcut
is pressed, before another countdown appears. The prior replay always injected
completion of OperatorHUDDone, hiding any wait in that phase.

The revised private replay leaves the modeled UI unfinished during reset and
executes the actual 13.0.3 OperatorHUDDone update and its UI-status helper. Preview5
stays in the cleanup phase and fails:
`reset stalled waiting for pause-menu completion before RetryPreparations`.
This catches the wait precondition; it is not a full live-game reproduction.

Preview6 removes the injected pause-menu retry event and restores the same
validated vtable[5] callback/argument used in the owner's working preview3.
The new replay reaches RetryPreparations without requiring UI completion. It
retains preview5's separate Quit correction and 2–8 fighter support.

After confirmed Quit, the replay marks the UI completed and runs the real
OperatorHUDDone controller/helper through its disconnect/sync child state and
onward into the exit sequence. Four retry phases and the empty-queue case pass.
Five host tests and sixteen standard ARM scenario executions also pass.

- NRO: 24,576 bytes; BSS: 4,096 bytes.
- SHA-256: `9b768edb901703ff1d1e147507eefd00a292dbd2d7cf6686e8c804fffb475114`.

UI state, most phase effects, asynchronous completion and SDK/rendering are still
modeled. This verifies the changed control path and native wait behavior; the
live reset still fails despite these passing tests. Countdown-Quit behavior
cannot be assessed until reset works again.

## 0.6.0-preview5 — native Quit queue correction candidate, 2026-11-30

Subsequent live result: the owner reports a reset freeze before the next countdown.
The earlier replay below forced initial HUD cleanup to finish and missed this.

The owner supplied a private 13.0.3 decompressed main executable after preview3
failed live testing. Its build ID and native code confirm the existing frame,
state-root and retry offsets. Preview5 retains preview4's native retry event,
its initial OperatorHUDDone cleanup and 2–8 fighter support. Its final retry
states are RetryPreparations, WaitForSyncWhenBeginning, SetupCamera,
AppearanceProduction and Melee. Native
pause-menu Quit appends its exit sequence without clearing an unconsumed tail.

The optional replay executes that retry routine, pause action dispatcher, event
handler and queue processor from the supplied executable together with the
compiled plugin. At AppearanceProduction with Melee still queued, both preview3
and preview4 enter Melee after Quit and leave the exit sequence behind it. This
is a replay result, not a report of live preview4 failure. The assertion fails with
`countdown Quit re-entered a battle phase before exit cleanup`.

Preview5 discards only an exact, nonempty suffix of those five retry states,
after validating the native Quit event, current retry scene, local match and
deque/memory bounds. The native handler then appends its unchanged exit sequence.
The replay passes at four retry phases and with an empty queue after Melee starts;
each run advances through OperatorHUDDone, ApplyParameters, Result,
WaitForSyncWhenEnding, FadeOutWhenEnding and Exit.

The standard suite passes five host tests and sixteen ARM startup/scenario runs.
The new guard regression covers all five suffixes, a block boundary, unrelated
events, other scenes, unsupported matches, malformed metadata/pointers and exact
original-call/return behavior. The existing two-controller and frame lifecycle
checks pass. The dispatcher fingerprint is required before installing the Quit
correction hook. Unknown layouts retain preview4's retry/fallback behavior.

- NRO: 24,576 bytes; BSS: 4,096 bytes.
- SHA-256: `ea34c2994541985e87286a5e995b9c63b5abc2eac41df9594e635f62f9de1d74`.

This is stronger evidence than a mock-only test: native queue operations and
dispatch decisions execute real game instructions. Asynchronous phase completion,
enter/exit effects, renderer and SDK behavior are still modeled. The replay does
not prove the exact live countdown phase or reproduce the entire visible freeze.
The queue defect is consistent with the reported recovery and timing; a live
Eden check is still required before claiming the user's softlock is fixed.
No game executables, disassemblies or user logs are committed or bundled.

## 0.6.0-preview4 — native retry event; 2–8 fighters, 2026-11-30

Static analysis of the owner's decompressed 13.0.3 main NSO identified the mod's
retry target as the battle sequencer's result-screen Retry method. The game's own
retry event additionally runs `StateOperatorHUDDone`. Details and offsets are in
[the investigation record](COUNTDOWN_DIAGNOSTICS.md). The real 13.0.3 event handler
and Retry method were executed from that dump in Unicorn with a mock sequencer.
With the plugin's event ID, the handler queues `OperatorHUDDone` followed by the
same five states that Retry queues. This used game code locally and is not
reproducible from this repository.

Repository checks: five host tests and fifteen compiled-NRO executions pass.

- Five runtime configurations, including the new native-sequencer mock.
- Independent controllers, now including Player 4 in a four-human match.
- Three controlled-stall probes, and a Quit-trace probe that also checks the
  sequencer state fields.
- The lifecycle regression, in both legacy and native modes.
- A native-retry test. It runs the ten real 13.0.3 event-compare instructions
  against the plugin's compiled event, checks the queue clear, checks 3/4/8-fighter
  acceptance, rejects CPU-only and out-of-range counts, and checks the legacy
  fallback for a changed instruction or handler.

The released preview3 NRO fails the native-retry test with
`native retry event was not dispatched`.

- NRO: 24,576 bytes; BSS: 4,096 bytes.
- SHA-256: `fad19cd829a6ed4b74847462f026244aa14918300ccb484369d38aab8a9a26d8`.

Not verified live: the countdown Quit fix and matches with more than two fighters.
The tests mock the sequencer after the event and do not run Smash's states.

## 0.6.0-preview3 — lifecycle corrected; Quit softlock persists, 2026-11-30

The owner tested preview3 and reports the same freeze. The supplied log confirms
the preview3 startup marker. After a restart and Plus/A input, every instrumented
original/helper call returns and subsequent heartbeats retain the same scene,
local mode, two fighters, results=false and ready=true. There is no evidence of
a blocked frame callback. The log does not identify the native transition that
failed or establish a safe change to it.

The supplied preview2 trace contains matched entry/return markers for every
instrumented original update and helper call. After early Quit input, frame
heartbeats continue with the same scene, local mode, two fighters, results=false
and ready=true; a later restart is recorded and the owner reports recovery.
A later Quit reaches results=true and ready=false. This is a recoverable
game-state softlock, not evidence of a blocked frame callback.

Code review identified that a successful retry bypassed the original update on
that frame. The new compiled-NRO lifecycle regression fails on preview2 with
`restart frame skipped the normal game update`. Preview3 removes that early
return and calls the original update once on successful-retry frames too.

Five host tests and ten ARM startup/scenario executions pass: four runtime
configurations, independent controllers, three controlled-stall probes, a live
callback/restart probe and the lifecycle regression. Checksum, repository and
ZIP/source checks pass. No user log files are published or bundled.

- NRO: 20,480 bytes; BSS: 4,096 bytes.
- SHA-256: `aa41ab87203617a57f9f84c9abda7ac8ffc102fd88e34ff7929bee4ec1861c55`.

The regression proves the skipped-update behavior is corrected. It does not
reproduce Smash's native Quit state machine, so it does not prove this was the
softlock's root cause. Live verification now shows that this correction does not
resolve the reported softlock. See [the investigation record](COUNTDOWN_DIAGNOSTICS.md)
for the remaining evidence needed; another identical freeze test is unnecessary.

## 0.6.0-preview2 — diagnostic validation, 2026-11-30

The supplied Eden log confirms preview1 restart requests without a guest
exception/backtrace. The owner additionally reports that the rematch shortcut
recovers the frozen screen, indicating the callback continues to run. The cause
of the stuck Quit transition is still unknown. User logs are not bundled or published with this project.

Preview2 adds short, bounded debug-only trace windows around menu/quit input after
a restart. The original frame, participant helpers and native log-writing calls
have entry/return markers. The probe adds a read-only HID snapshot; it does not
change the restart gate, retry target or retry calling convention.

All five host tests pass, including AddressSanitizer and the probe input/limit
test. Four existing ARM configurations and the independent-controller scenario
pass. Three additional compiled-NRO tests inject controlled mock stalls and
verify the last marker is original.enter, fighter.count.enter or file.write.enter.
A fourth diagnostic scenario checks callback heartbeats and a later restart
after Quit input. The old preview1 NRO fails the marker test because it contains
no probe records.
These are tests of diagnostics, not a reproduction or fix of Smash's real freeze.

- NRO: 20,480 bytes; BSS: 4,096 bytes.
- SHA-256: `d2631ec20bf70b9e034b9f637881fe36bcb2615ddbed40a55b86b4e5f479c102`.

See [the diagnostic run instructions](COUNTDOWN_DIAGNOSTICS.md). A new game-session
log from this diagnostic build is needed to continue investigating the freeze.

## 0.6.0-preview1 — automated validation, 2026-11-30

The previous NRO and the actual host eligibility path both rejected a two-human
local match. The new multiplayer regression failed against v0.5.0 with
`AssertionError: local human-versus-human match was rejected`, before the fix.

The fixed NRO passes the four existing ARM runtime configurations and a fifth
two-controller scenario. Either human can trigger a retry; buttons split between
controllers cannot form the chord. Disconnected input is ignored, simultaneous
requests produce one retry, and holding the chord does not loop. Human/CPU
matches still pass; online, training, CPU-only and larger matches remain blocked.
All four host tests, including the AddressSanitizer mode-output test, pass.

- NRO: 16,384 bytes; BSS: 4,096 bytes.
- SHA-256: `a1ef57245c8ffdd248147cf65b8051e619404e1139754f2eb5c54dbb26cdc1c6`.

These tests run the compiled plugin against game/SDK mocks. The preview has not
been tested in Eden with two real players.

### Open crash report

The owner reports Smash crashing while Eden remains open after using the mod
to restart, then pausing and choosing Quit during the new 3–2–1 countdown.
The existing simulator does not implement the
real game's pause-menu Quit operation or scene destruction, so it cannot reproduce
or determine the cause of that crash. This preview changes match eligibility;
it does not claim to fix the crash or change retry/quit behavior.

Needed evidence: `sdmc/cpu_rematch.log` and the latest emulator log under Eden's
`log` directory from a crashed session, copied before the next launch.

## Historical v0.5.0 validation

## Manual runtime confirmation

On 2026-11-01 the project owner confirmed v0.5.0 working on their Windows/Eden
setup with Smash Ultimate 13.0.3, both for mid-match restarts and during GAME!.
This is a reported manual test on one setup, not an automated emulator test.
Other emulator versions, rule combinations and platforms remain unverified.


## Compiled artifact

- Zig 0.13.0, Cortex-A57/AArch64, warnings treated as errors.
- NRO: 16,384 bytes; BSS: 4,096 bytes.
- SHA-256: `2822666a1527dd25e1e4b3e25ff25c64757ac80469329bf258122e7fa78d00a1`.
- NRO/MOD0 headers and bounds: checked by build script.
- Imports: Skyline A64HookFunction, getRegionAddress, SDK LookupSymbol.
- No C++/Linux runtime dependencies; 3 AArch64 JUMP_SLOT relocations.

## Regression evidence

- Original 4-byte mode storage: AddressSanitizer detects overflow when mock callee
  writes an 8-byte submode result. Corrected storage passes.
- Original v03 compiled ARM binary: wide submode write makes mode read back as zero.
- V04 compiled ARM binary: readable data-section vtable is rejected.
- V05 compiled ARM binary: both read-only and module-data vtables reach mock retry.

## ARM runtime matrix

| Vtable | Controller | ID | Mode write | Addresses | Result |
|---|---|---|---|---|---|
| RO | Pro | 0 | 8 bytes | User-log layout | Pass |
| Data | Pro | 0 | 8 bytes | User-log layout | Pass |
| Data | Paired Joy-Con | 1 | 4 bytes | Game 0x7100000000; plugin 0x5000000000 | Pass |
| RO | Handheld | 32 | 8 bytes | User-log layout | Pass |

The harness executes the delivered NRO, not a host recompilation of the plugin.
It models game data and SDK functions and verifies that the native ARM callback
receives the correct state pointer. It checks stack and callee-saved registers.

Positive and negative scenarios: initialization, eligible 1v1 CPU match, inputs,
repeated requests, held/released keys, cooldown, simulated post-GAME ready-flag
transition, invalid mode/count/CPU mix, results, disconnected input, invalid pointer
chain, invalid target, and matching file/debug diagnostics.

All four host tests pass: mode/ASan, startup, native-filesystem mocks, input gate.

## What remains unverified

Broad compatibility with other Eden versions, rule combinations and platforms;
detailed retry side effects and result/stat recording; repeatability beyond the
manual confirmation on one setup. The simulated post-GAME case assumes the battle
remains loaded and the results-mode flag has not changed. It does not establish
that those conditions hold at the desired instant in the real game.

The automated tests here do not run Eden or the real game. The manual confirmation
above supplies the live runtime evidence. No empirical success probability is claimed.
