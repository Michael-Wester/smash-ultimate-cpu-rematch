# Countdown Quit investigation — preview3 still fails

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
game's countdown Quit transition.

## Preview3 live result

The owner reports the same failure on preview3. The new log confirms that this
build was loaded, the retry call returned, and normal game updates returned on
the restart frame and after Quit input. Heartbeats continue in the same battle
state. Restoring the skipped update did not fix the softlock.

Approximate elapsed times in the supplied preview3 session:

| Event | Seconds | Observation |
| --- | --- | --- |
| Retry | 43.35 | Retry entry and return recorded |
| Plus | 44.35 | Pause intent observed |
| First A | 45.22 | Same local battle; two fighters; ready=true; results=false |
| Second A | 46.00 | Confirmation intent observed |
| Later heartbeats | 46.99–55.99 | Same battle state; original/helper calls keep returning |

The trace measures input intent, not the pause menu's internal state. It does
not prove which native flag or transition is wrong. There is no basis here for
changing the retry address, writing guessed scene fields, or claiming a native
Quit fix from mock tests.

## Next evidence, without another freeze test

The missing evidence is the native retry/scene implementation for **13.0.3**.
The exported SDK bindings and upstream retry mods do not supply the relevant
Quit cleanup logic. The public cross-reference database checked during this
investigation targets 13.0.5 and does not include a decompilation of this retry
function; its offsets alone are insufficient for a 13.0.3 patch.

Eden has a **Dump Decompressed NSOs** option under its Filesystem settings. Enable
it, launch the installed 13.0.3 game once, and stop emulation after it boots.
The main executable is written under the configured Dump Root, normally:

```text
dump/01006A800016E000/nso/main-<build-id>.nso
```

Disable the option afterward. A private copy of that one file permits static
analysis of the actual retry implementation without reproducing the softlock.
No new mod or gameplay test is needed for this collection. Do not commit game
executables or user logs to this repository.

The relevant Eden source is
[the Filesystem settings UI](https://git.eden-emu.dev/eden-emu/eden/src/branch/master/src/yuzu/configuration/configure_filesystem.ui)
and [PatchManager::PatchNSO](https://git.eden-emu.dev/eden-emu/eden/src/branch/master/src/core/file_sys/patch_manager.cpp).

Until a proper fix is verified, wait for GO before pausing to quit. The owner
reports that quitting after GO works and that the rematch shortcut recovers an
existing softlock.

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
