# Smash Ultimate Local Rematch

Restart a local fight without returning to character or stage selection.
Keep the same characters, stage and rules.

**Preview 0.6.0-preview4 supports local matches of 2 to 8 fighters with at least
one human.** Requires Super Smash Bros. Ultimate **13.0.3** on Eden, with Skyline
installed. Matches with more than two fighters and the countdown Quit fix have passed
automated tests and still need a live-game test.

**Countdown Quit freeze, candidate fix:** earlier previews could leave Smash frozen
after a mod restart if you paused and chose Quit during the 3–2–1 countdown.
Preview4 restarts through the game's own retry sequence instead of the
result-screen Retry action used before. See [the investigation record](docs/COUNTDOWN_DIAGNOSTICS.md).
If it still freezes, the rematch shortcut recovers it. Please send the logs
described below.

## Download and install

**[Download preview4](https://raw.githubusercontent.com/Michael-Wester/smash-ultimate-cpu-rematch/refs/heads/fix/local-versus-rematches/dist/cpu-rematch-13.0.3-v0.6.0-preview4.zip)**

1. Stop Smash completely.
2. In Eden, select **File → Open Eden Folder**.
3. Extract the ZIP's `sdmc` folder into that folder, merging folders when asked.
   Replace `libcpu_rematch.nro` and keep only one copy of the plugin.
4. Start regular local Smash with 2 to 8 fighters, at least one of them human.

The installed file should be here, inside your Eden folder:

```text
sdmc/atmosphere/contents/01006A800016E000/romfs/skyline/plugins/libcpu_rematch.nro
```

Skyline is a separate download from
[Skyline releases](https://github.com/skyline-dev/skyline/releases). Its `exefs`
folder, containing `main.npdm` and `subsdk9`, must sit beside the `romfs` folder
above. ARCropolis is not required.

## How to rematch

Any human player can hold the two shoulder buttons and tap the face button:

| Controller | Shortcut |
| --- | --- |
| Switch Pro | **L + R + Y** |
| Xbox with the tested Eden mapping | **LB + RB + X** |

These are the upper shoulder buttons. With a custom mapping, use whichever
buttons Eden assigns to **Switch L, R and Y**, all on the same controller.

Use the shortcut after GO or immediately during **GAME!**, before the results
screen loads. Release it before trying again. The normal reload/countdown still
plays. Training, online play, CPU-only matches and the results screen remain
unsupported.

## Troubleshooting

Check the game version, Skyline installation and controller mapping. The plugin
writes `sdmc/cpu_rematch.log`. For a crash report, also include the latest
emulator log from the `log` folder in Eden's data directory. Copy the logs
after Smash crashes and before starting it again, which can overwrite them.

No network access is needed for rematching. To uninstall, stop the game and delete
`libcpu_rematch.nro`. Restarting can skip normal result recording for that match.

## Source and license

See [building and testing](docs/DEVELOPMENT.md), [validation notes](docs/VALIDATION.md)
and [credits](CREDITS.md). Source is licensed under [AGPL-3.0-or-later](LICENSE).
This is an independent community mod; no game files, firmware or keys are included.
