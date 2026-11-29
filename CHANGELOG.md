# Changelog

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
