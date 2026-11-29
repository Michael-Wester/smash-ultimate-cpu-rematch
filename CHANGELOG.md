# Changelog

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
