# Provenance: Darling on macOS (`src/startup/mldr-macos/`, `src/libsystem-macos/`, `src/hosttools/macos/`)

Rules: Darling's `AGENTS.md` sections 4, 5 and 7 apply. No disassembly of Apple binaries, no
Apple binaries copied into the repo, no source-available-but-not-free Apple material.

## Accepted licence set

- Darling-authored code under the macOS host directories listed above: GPL-3.0-only (same as Darling).
- MIT/BSD code, with attribution recorded here.
- GPL-2.0-or-later: the Dolphin-derived PPC engine (darling-dolphin-ppc), fetched at build time and patched,
  never vendored. GPL-3.0-or-later: files derived from Darling's own GPL-3.0-or-later sources (for
  example `src/startup/mldr-macos/emu/ppc/darwin_ppc.cpp`).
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

## PowerPC engine (`src/startup/mldr-macos/emu/ppc/`)

| Item | Source | Licence |
|---|---|---|
| `dolphin-ppc-darwin.patch` | patch for darlinghq/darling-dolphin-ppc at 0257b60c (Dolphin's PPC cores), fetched by `run.sh`, not vendored | GPL-2.0-or-later (the patch is ours, same licence as the files it changes) |
| `darwin_ppc.cpp` | derived from Darling's `emu/ppc/backend/darling_ppc.cpp` (Lubos Dolezel) | GPL-3.0-or-later |
| `ppc_host.c`, `mkguest.py`, `CMakeLists.txt`, `run.sh` | written for this fork, from the public PowerPC and Mach-O file formats | GPL-3.0-only |

The test guest is assembled by `mkguest.py` from public PowerPC instruction encodings; no Apple tool,
binary or disassembly is involved. Linked as one executable, the GPL-2.0-or-later engine and the
GPL-3.0 harness combine under GPL-3.

## 68k engine (checked 2026-12-11)

| Item | Licence | Note |
|---|---|---|
| Moira (Dirk W. Hoffmann), submodule `src/external/moira` = `darlinghq/darling-moira` at e9180ba7 ("Moira core at upstream 6fe859828f40") | MIT, `Moira/LICENSE`: "Copyright (c) 2019 - 2026 Dirk W. Hoffmann"; root `LICENSE` says the core is MIT and the upstream testing apps carry other licences | Compatible with GPL-3.0-only. Not copied into our tree: `src/startup/mldr-macos/emu/m68k/run.sh` compiles the submodule's core files (the list in its `CMakeLists.txt`) with `-DMOIRA_EMULATE_ADDRESS_ERROR=true`, the caches off as in Darling's `emu/m68k/CMakeLists.txt`. Only the `Moira/` core dir is vendored, so the upstream testing apps (Musashi, UAE, MAME, binutils) are not present. |
| `src/startup/mldr-macos/emu/m68k/` harness and `gen_guests.py` | GPL-3.0-only (ours) | Hand-assembled guests from the public M68000 programmer's reference bit layouts; encodings are cross-checked against Moira's disassembler. No Apple ROM, system software or tools. The harness enables Moira's address-error emulation and its disassembler, which Darling's own build does not. |

Darling's `THIRD-PARTY-NOTICES.md` has no Moira entry as of this fork point. A shipped binary that
links Moira needs the MIT notice added there (follow-up, not done in this PR).
