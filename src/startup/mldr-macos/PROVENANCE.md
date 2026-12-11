# Provenance: Darling on macOS (`src/startup/mldr-macos/`, `src/libsystem-macos/`, `src/hosttools/macos/`)

Rules: Darling's `AGENTS.md` sections 4, 5 and 7 apply. No disassembly of Apple binaries, no
Apple binaries copied into the repo, no source-available-but-not-free Apple material.

## Accepted licence set

- Darling-authored code under the macOS host directories listed above: GPL-3.0-only (same as Darling).
- MIT/BSD code, with attribution recorded here.
- Apple open-source code under APSL-2.0 only where Darling already ships it from its own
  submodule. It stays in the submodule's files or in separate dylibs and is never merged into GPL
  launcher source files. Licence text is in each submodule's `APPLE_LICENSE`.

## Submodules considered by the macOS port (checked 2026-12-11)

| Path | Licence file | Used for |
|---|---|---|
| `src/external/xnu` | `APPLE_LICENSE` (APSL-2.0) | later: `libsyscall` for the private libSystem |
| `src/external/libsystem` | `APPLE_LICENSE` (APSL-2.0) | later: the private libSystem |
| `src/external/libplatform` | `LICENSE` | later: the private libSystem |
| `src/external/libpthread` | none found at top level, to be checked before use | later: the private libSystem |

The mapper, the binder and the private libSystem (`src/libsystem-macos/`) use no code from these submodules. The syscall stubs (write, getpid, exit, _exit; nanosleep via select, BSD 93; seven exports with dyld_stub_binder) are written
from the public BSD syscall interface (syscall numbers, calling convention) and our own probes
on macOS 26.1.

## Sources of behaviour knowledge

- Black-box probes run on macOS 26.1 arm64 under Rosetta; the tests under `src/startup/mldr-macos/tests/` pin what was observed.
- Darling's own `src/startup/mldr/` (GPL-3.0) for the Mach-O mapping logic being ported.
- No third-party application was inspected.
