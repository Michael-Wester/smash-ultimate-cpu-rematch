# Countdown Quit investigation — preview4 candidate fix

Reported issue: after a mod restart, Pause → Quit during the new 3–2–1 countdown
left Smash frozen while Eden kept running. Another rematch recovered it.
Preview2 and preview3 traces showed every frame callback returning, with the
game still in the same local battle. Preview3 restored the skipped frame update
and still froze.

## What the 13.0.3 executable shows

The owner supplied Eden's decompressed main NSO for 13.0.3 (build ID
`730C2141EEBF9885E4857E7E50EAE441D46925DF`). Static analysis of that file
(module-relative offsets below) identifies the object the mod's pointer walk
reaches. It is the regular-battle **state sequencer**, vtable `+0x506c088`. The
hooked frame function `+0x135b810` is that sequencer's update. It holds:

- a stack of active states;
- a FIFO of next states (`std::deque`, size at `+0xe8`);
- a list of pending commands (`std::deque`, size at `+0x120`). Commands either
  exit all states, exit the top state, push a named state (Pause) or resume;
- the active state's hash40 name at `+0x128`.

State names were recovered by matching hash40 values against strings in the
executable. The relevant sequencer methods:

| Slot | Function | What it queues |
| --- | --- | --- |
| 1 | `+0x14d6de0` | push `StatePause` over the current state |
| 2 | `+0x14d6e80` | Quit: exit all, then `StateRightExpression`, `StateFadeOutWhenEnding`, `StateExit` |
| 5 | `+0x14d7770` | clear, exit all, then `RetryPreparations`, `WaitForSyncWhenBeginning`, `SetupCamera`, `AppearanceProduction`, `Melee` |
| 18 | `+0x14d7ef0` | event handler; retry event `0x1850796a35` queues `StateOperatorHUDDone` first, then the same five states as slot 5 |

Preview1–3 called slot 5 directly. In the game, slot 5 is the result-screen
**Retry/Continue** action (`+0x150e77c`). It runs only after the match-ending
sequence, which always includes `StateOperatorHUDDone`. When Smash retries from a
running battle itself, it uses the retry event in slot 18. That queues
`StateOperatorHUDDone` before `StateRetryPreparations`.

`StateOperatorHUDDone`'s exit (`+0x1502d60`) tears down the pause "operator"
record and HUD. It removes the active menu object, resets the pausing-player
fields to −1 and settles fade flags. The direct slot-5 call skipped this
teardown. That is the only difference between the mod's retry sequence and the
game's own, and the most likely cause: the next Quit runs with operator state left
over from the interrupted match. The exact field that stalls Quit has not been
isolated. A rematch recovering the freeze is consistent with this, because slot 5
rebuilds the sequence.

Executing the real 13.0.3 functions from the dump in an emulator, with an empty
mock sequencer, gives:

```text
slot 18 + retry event: command {exit-all}; queue OperatorHUDDone, RetryPreparations,
                       WaitForSyncWhenBeginning, SetupCamera, AppearanceProduction, Melee
slot 5 (preview1-3):   command {exit-all}; queue RetryPreparations, WaitForSyncWhenBeginning,
                       SetupCamera, AppearanceProduction, Melee
```

That emulation used the game's own code and is not part of this repository,
because it needs the game executable.

## Preview4 change

The mod now dispatches the game's own retry event to the sequencer's handler.
It first clears pending commands and queued states, as slot 5 does, so a rematch
during **GAME!** replaces the ending sequence. Both containers hold plain values,
so an empty size is a valid `std::deque`.

Before dispatching, the plugin requires:

- the sequencer vtable, slot 5 and slot 18 at their exact 13.0.3 addresses;
- ten unchanged instruction words of the handler's event compare (`+0x14d7f00`);
- writable sequencer memory.

If any check fails, it logs `legacy result-screen retry` and uses the preview3
call, so an unrecognized layout cannot newly break rematches.

This is a source-level fix derived from the executable. **It still needs one live
test** of the original steps: rematch, pause during 3–2–1, Quit.

## Trace records

Startup identifies `0.6.0-preview4 CANDIDATE`. Restart lines report
`Restart requested: native retry event.` with the previous sequencer state and
any discarded commands/states. After a restart, Plus/Quit input arms the bounded
`[CPU-REMATCH-QUIT-TRACE-preview4]` probe. Its snapshots now include the
sequencer's active state and counts, read through a validated pointer walk:

```text
sequencer.state=0x...  sequencer.commands=0x...  sequencer.queued=0x...
```

| State | hash40 |
| --- | --- |
| `StateOperatorHUDDone` | `0x00000014386b6162` |
| `StateRetryPreparations` | `0x000000160b952806` |
| `StateWaitForSyncWhenBeginning` | `0x0000001dc703029d` |
| `StateSetupCamera` | `0x00000010321cf942` |
| `StateAppearanceProduction` | `0x000000196a120026` |
| `StateMelee` | `0x0000000a0621827c` |
| `StatePause` | `0x0000000a1e5c6b30` |
| `StateRightExpression` | `0x0000001406eb2495` |
| `StateFadeOutWhenEnding` | `0x00000016d59fe35f` |
| `StateExit` | `0x000000095ed0df7d` |

If the freeze recurs, the heartbeat's `sequencer.state` identifies the stuck state.

## Earlier record

Preview3 restored the game update on the restart frame. Live testing showed the
same softlock: the retry call returned, updates continued, and heartbeats showed
the same battle state after Quit input. Preview2 added the bounded trace. Do not
commit game executables or user logs to this repository.
