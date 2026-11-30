# Building and testing

Installing the mod does not require any of these tools. Download the ZIP linked
in [README.md](../README.md) if you just want to play.

## Setup

Use **Python 3.10+**, **Git** and a **C++17 compiler** (`g++` or `clang++`). The full
test runner targets Linux; Ubuntu 24.04 is used in CI.

From the repository root:

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements-dev.txt
```

The requirements include Zig **0.13.0** for cross-compilation, Unicorn for ARM
simulation and PyYAML for repository checks. No devkitPro installation is needed.

## Run the checks

```sh
.venv/bin/python scripts/check_repository.py
.venv/bin/python source/run_checks.py
sha256sum --check SHA256SUMS.txt
```

The repository check reads tracked files. Stage new files with `git add` first.
The plugin runner rebuilds the NRO, runs five host tests (including an
AddressSanitizer test) and executes the compiled ARM plugin in five simulated
runtime configurations, then tests independent local controllers and verifies call-location markers
using three controlled mock stalls and a continuing-callback/restart sequence.
Additional compiled-NRO tests verify that every incoming frame calls the original
update once and that the Quit correction respects event, scene, match and memory
guards, including retry tails spanning two deque blocks. The native-retry regression
requires the shortcut to call validated vtable[5] directly, exercises 3 to 8
fighters, and rejects the pause-menu retry route and invalid retry targets.
The runner finds the Zig executable supplied by `ziglang` automatically;
alternatively pass `--zig /path/to/zig`.

The checksum compares the rebuilt NRO with the checked-in preview binary. An
intentional source change may require a new binary, checksum and install ZIP.
Review [validation notes](VALIDATION.md) before claiming game compatibility:
the standard automated checks use mocked game/SDK behavior and do not run Eden.

## Optional native Quit replay

With an owner's privately supplied **13.0.3 Eden decompressed main NSO dump**:

```sh
.venv/bin/python source/test_native_quit.py \
  sdmc/atmosphere/contents/01006A800016E000/romfs/skyline/plugins/libcpu_rematch.nro \
  /private/path/main-730C2141EEBF9885E4857E7E50EAE441D46925DF.nso
```

The replay checks the build ID, relocates the supplied image in memory and runs
the native retry routine, pause action dispatcher, event handler, queue processor
and OperatorHUDDone update/helper together with the compiled plugin. UI status
stays unfinished during reset and is completed after confirmed Quit. Other SDK
calls, phase effects, asynchronous completion and rendering remain modeled.
It checks native transitions and the UI wait, not full Eden behavior.
The executable is neither included nor downloaded by this project;
this replay is separate from CI. Keep dumps outside the repository.

With preview4/5, it fails at `reset stalled waiting for pause-menu completion
before RetryPreparations`. Preview3 passes reset but fails at `countdown Quit
re-entered a battle phase before exit cleanup`.

## Build only

With a separate Zig 0.13.0 installation:

```sh
python3 source/build.py --zig /path/to/zig
```

The plugin is written to
`sdmc/atmosphere/contents/01006A800016E000/romfs/skyline/plugins/libcpu_rematch.nro`.
Intermediate ELF files and a build manifest go in ignored `build/`.

## Contributing

Open a pull request describing the problem, the resulting behavior and the
checks you ran. Preserve the version and memory checks and keep changes scoped
to regular local matches of 2 to 8 fighters with at least one human. Include regression coverage for behavior changes.
Keep source, release files and documentation consistent when changing the mod.
