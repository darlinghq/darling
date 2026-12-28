# Provenance: Darling on macOS (`src/startup/mldr/macos/`, `src/startup/mldr/emu/{ppc,m68k,fex}/macos/`, `tests/mldr/macos/`)

Rules: Darling's `AGENTS.md` sections 4, 5 and 7 apply. No disassembly of Apple binaries, no
Apple binaries copied into the repo, no source-available-but-not-free Apple material.

## Accepted licence set

- Darling-authored code under `src/startup/mldr/macos/`, `src/startup/mldr/emu/{ppc,m68k,fex}/macos/` and `tests/mldr/macos/`:
  GPL-3.0-only (same as Darling), except the guest dyld's `rt/`, `shim/`, `shim-sdk/` and `patches/` under
  `src/startup/mldr/macos/dyld-port/`, which are APSL-2.0 (see the guest dynamic linker section below).
- MIT/BSD code, with attribution recorded here.
- GPL-2.0-or-later: the Dolphin-derived PPC engine (darling-dolphin-ppc), fetched at build time and patched,
  never vendored. GPL-3.0-or-later: files derived from Darling's own GPL-3.0-or-later sources (for
  example `src/startup/mldr/emu/ppc/macos/darwin_ppc.cpp`).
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

The mapper, the binder and the private libSystem (`src/startup/mldr/macos/libsystem/`) use no code from these submodules. The syscall stubs (write, getpid, exit, _exit; nanosleep via select, BSD 93; seven exports with dyld_stub_binder) are written
from the public BSD syscall interface (syscall numbers, calling convention) and our own probes
on macOS 26.1.

## Sources of behaviour knowledge

- Black-box probes run on macOS 26.1 arm64 under Rosetta; the tests under `tests/mldr/macos/` pin what was observed.
- Darling's own `src/startup/mldr/` (GPL-3.0) for the Mach-O mapping logic being ported.
- No third-party application was inspected.

## PowerPC engine (`src/startup/mldr/emu/ppc/macos/`)

| Item | Source | Licence |
|---|---|---|
| `dolphin-ppc-darwin.patch` | patch for darlinghq/darling-dolphin-ppc at 2abecd8f (Dolphin's PPC cores), fetched by `run.sh`, not vendored | GPL-2.0-or-later (the patch is ours, same licence as the files it changes) |
| `darwin_ppc.cpp` | derived from Darling's `emu/ppc/backend/darling_ppc.cpp` (Lubos Dolezel); the parts common to both are in `emu/ppc/backend/darling_ppc_common.h`, which both include | GPL-3.0-or-later |
| `ppc_host.c`, `mkguest.py`, `CMakeLists.txt`, `run.sh` | written for this fork, from the public PowerPC and Mach-O file formats | GPL-3.0-only |

The test guest is assembled by `mkguest.py` from public PowerPC instruction encodings; no Apple tool,
binary or disassembly is involved. Linked as one executable, the GPL-2.0-or-later engine and the
GPL-3.0 harness combine under GPL-3.

## 68k engine (checked 2026-12-11)

| Item | Licence | Note |
|---|---|---|
| Moira (Dirk W. Hoffmann), submodule `src/external/moira` = `darlinghq/darling-moira` at e9180ba7 ("Moira core at upstream 6fe859828f40") | MIT, `Moira/LICENSE`: "Copyright (c) 2019 - 2026 Dirk W. Hoffmann"; root `LICENSE` says the core is MIT and the upstream testing apps carry other licences | Compatible with GPL-3.0-only. Not copied into our tree: `src/startup/mldr/emu/m68k/macos/run.sh` compiles the submodule's core files (the list in its `CMakeLists.txt`) with `-DMOIRA_EMULATE_ADDRESS_ERROR=true`, the caches off as in Darling's `emu/m68k/CMakeLists.txt`. Only the `Moira/` core dir is vendored, so the upstream testing apps (Musashi, UAE, MAME, binutils) are not present. |
| `src/startup/mldr/emu/m68k/macos/` harness and `gen_guests.py` | GPL-3.0-only (ours) | Hand-assembled guests from the public M68000 programmer's reference bit layouts; encodings are cross-checked against Moira's disassembler. No Apple ROM, system software or tools. The harness enables Moira's address-error emulation and its disassembler, which Darling's own build does not. |

Darling's `THIRD-PARTY-NOTICES.md` has no Moira entry as of this fork point. A shipped binary that
links Moira needs the MIT notice added there (follow-up, not done in this PR).

## x86_64 engine (`src/startup/mldr/emu/fex/macos/`)

| Item | Source | Licence |
|---|---|---|
| FEXCore with a Darwin arm64 port | `Zagrios/FEX` at ea5cd565957966dd12e8404cd955861b459e332f (fork of FEX-Emu/FEX that contains Darling's FEX_VERSION pin 8e95a994 as an ancestor), fetched by `fetch.sh`, never vendored, patched in a copy by `patches/0001-x86_64-guestbase-sandbox.patch` and `patches/0002-i386-sysenter.patch` (MIT) | MIT (`LICENSE`, Copyright (c) 2019 Ryan Houdek, unchanged by the fork) |
| Build-time externals, fetched at the fork's gitlink SHAs | unordered_dense (MIT, Copyright 2022 Martin Leitner-Ankerl), xxHash (BSD-2-Clause, Copyright 2012-2021 Yann Collet), fmt (MIT, Copyright 2012-present Victor Zverovich), range-v3 (Boost Software License 1.0) | permissive; not redistributed |
| Externals vendored inside the fork and linked into FEXCore | `External/SoftFloat-3e`: Berkeley SoftFloat 3e, BSD 3-clause in each source header (per-file headers read 2011-2014 up to 2011-2018 and one file 2017, The Regents of the University of California; package by John R. Hauser), no LICENSE file; `External/cephes`: its `LICENSE` says "The cephes math library is BSD licensed" and quotes the original netlib notice (free use, no support or guarantee); the BSD relicensing rests on an email in which the author (Stephen Moshier) allowed it, reproduced in that file. Weak provenance: no signed grant, flag for legal review before shipping; `External/tiny-json`: MIT, Copyright 2018 Rafa Garcia | permissive; read from the files at the pinned commit |
| `fex_host.cpp` | structure follows Darling's `emu/fex/darling_fexcore_adapter.cpp` (thread, call-return stack, CS setup, syscall handler contract). That adapter file carries no licence header, so the GPL-3.0-or-later header follows the sibling `src/startup/mldr/emu/ppc/macos/darwin_ppc.cpp` | GPL-3.0-or-later |
| `mkguest.py`, `run.sh`, `fetch.sh` | written for this fork from the public x86-64 opcode encodings and the Darwin x86_64 syscall convention | GPL-3.0-only |
| `fex_mem_emu.h` | written for this fork from the public ARMv8-A instruction encodings for mixed 4K/16K host-page fault emulation | GPL-3.0-only |

MIT code linked into a GPL-3 executable is compatible; the MIT notice must travel with any shipped binary
(add FEX, SoftFloat, cephes, tiny-json, fmt, xxHash, unordered_dense and range-v3 to Darling's `THIRD-PARTY-NOTICES.md`, follow-up, not done in this PR). Rejected forks: `willfaust/FEX` (its
own changes are GPL-3.0-or-later, iOS/Wine-ARM64EC oriented, 1131 commits behind FEX main) and
`alamshafil/fexcore-darwin` (July FEX base, vendored dependency trees, written for a PS5 emulator, its README
says its own commits were AI-assisted). No Apple binary, header dump or disassembly is involved; the guests
are hand-assembled.

Harness notes. Both x86_64 (64 GiB) and i386 (4 GiB) are confined to their guest windows by `PROT_NONE` guards (`>= 1 MiB` below, `>= 4 GiB - 1 MiB` above in normal builds; for flat images only, the test-only `-DFEX_SANDBOX_CANARY_TEST` macro maps a 16 KiB RW canary page at `g_win - 0x200000` within the 3 MiB reservation below and narrows the upper guard to `>= 4 GiB - 3 MiB`). In 64-bit mode, `patches/0001-x86_64-guestbase-sandbox.patch` (MIT, applied with `--batch --fuzz=0` to a stamped copy `$OUT/fex-src-patched`) adds NZCV-preserving `GuestPtrChecked` (`MemoryOps.cpp`) redirecting guest addresses `>= 2^36` to `GUESTBASE - 0x80000` (center of the 1 MiB lower guard, keeping peeled offsets `[-16 KiB, +128 KiB]` inside `PROT_NONE`, per the patch comment; `Addressing.cpp:135` caps peeling to `(-16384, +16384)`), routes all direct `GUESTBASE` sites (`GuestPtr`, `GuestToHost`, `Emulate128BitGather`, `Push`/`PushTwo`, `Pop`/`PopTwo`, `MemSet` with `Prefix`, `MemCpy`, `CASPair` incl. `TMP1` spill in `InPlace`, `ValidateCode`) through it, includes `<FEXCore/Utils/GuestBase.h>` in `Addressing.cpp` while disabling `ScaledRegisterLoadstore` and capping `!Is32Bit` offset peeling to `(-16384, +16384)` under `FEX_GUEST_BASE`, and switches `LoadSegmentDescriptor` to `1 | IR::OffsetScaleHostBase`. In 32-bit mode, `patches/0002-i386-sysenter.patch` (MIT) routes `SYSENTER` (`0F 34`) through `Secondary_ArchSelect_LUT[ENTRY_34]` (`SyscallOp(false)` with `FLAGS_BLOCK_END` in 32-bit mode, `UnimplementedOp` in 64-bit mode), and `HandleSyscall32` (`fex_host.cpp`) reads args from `ecx+4`, saves `edx` before 64-bit returns overwrite `REG_RDX`, and returns with `eip=edx`, `esp=ecx` (failing closed on prefixed `0F 34`/`CD 80`). `host_features()` (`fex_host.cpp`) zero-initializes `SupportsSVE*` and pins `f.SupportsMOPS = 0` (avoiding latent backward-`MOPS` underflow on future CPUs); Apple Silicon M1-M4 lacks SVE (latent SVE gather paths remain unpatched). `fault_far` now reports `guest 0xfffffffffff80000 (outside the guest window), pc in JIT code buffer: 1`. `tests/mldr/macos/fex_sandbox.sh` verifies zero `SANDBOX_BREACH` in production `fex_host`, 9/9 escape guests confined (8 redirected to `0xfffffffffff80000`, `escape_rep_stos_overrun` faulting at `0xffffffff0` inside or `0x1000000000` outside the window), and 3/3 FEXCore mutations breaching the test canary (`no_guestptr_check`, `allow_scaled_reg`, `allow_large_disp`, `rc=71`). Syscall buffers (`write`, `mprotect`), `gmem` strict 4K mixed-page faults (`gmem_set_strict(1)`, `fex_mem_emu.h`, `GuardedCodeViews`), and `CanReadGuestCode` remain range-checked against the window; `x86guest/run.sh` (incl. 306-line BSD diff and `lldb` region check) and `emu/fex/macos/run.sh` pass. (Pre-existing note: `i386guest/run.sh` `regions.py` flags the 12 KiB `< 16 KiB` `libsystem` page under strict mode while all functional, 303-line BSD diff, and negative tests pass.) The syscall convention is the Darwin x86_64 one
Darling's x86_64 guests use. `hw.optional.arm.FEAT_*` sysctls stand in for `FEX::FetchHostFeatures`, which is not built on
Darwin and reads ID_AA64* registers that raise SIGILL here. The `mprotect4k` test shows only that the host's
`mprotect` returns EINVAL for a 4 KiB subrange of a 16 KiB page; FEXCore itself does nothing about it.
Untested best-effort paths: the SIGILL branch of the host signal handler and the "pc not in JIT code buffer" outcome of
the fault report have no test. Guest `exit(70)` is rejected (70 is the harness failure status), as is any status above 255.

### i386 guests

No new third-party code; the pinned fork is patched only by `patches/0001-x86_64-guestbase-sandbox.patch` and `patches/0002-i386-sysenter.patch` (above). Sources: Darling's `emu/fex/darling_fexcore_adapter.cpp` (read only: it selects 32-bit
mode with `CONFIG_IS64BIT_MODE=0` and a code segment with L=0, D=1; `int $0x80` is two bytes and FEX leaves RIP on it) and the public i386
Mach-O and Darwin syscall conventions (`mkguest.py` documents them). The `mkguest.py` Mach-O images (i386, x86_64, fat) are written by hand
from the public Mach-O file format; no Apple tool, binary or resource is involved.

Findings on the pin (checked by running guests, `src/startup/mldr/emu/fex/macos/run.sh`):
- FEXCore keeps its 32-bit x86 mode: per-block decode mode from CS.L, `Is64BitMode` config, a 4 GiB `VirtualMemSize`, `int 0x80`
  translated to the syscall handler, and a Darwin-added comment on far transfers to a compatibility segment. The Darwin changes did not remove it.
- `sysenter` (`0F 34`) is translated in 32-bit mode by `patches/0002-i386-sysenter.patch` (`Secondary_ArchSelect_LUT[ENTRY_34]`) and `HandleSyscall32` (`ecx+4` args, `edx` return EIP, `esp=ecx`, failing closed on prefixed forms by opcode check, unexercised by a prefixed guest test); 64-bit mode remains `UnimplementedOp` (`#UD`). Verified by `emu/fex/macos/run.sh` and `tests/mldr/macos/fex_sysenter.sh` (6/6 guests, x86_64 `#UD`, and 3/3 mutation probes).
- 32-bit address generation: a displacement under 16 KiB is added to the 32-bit address in 64-bit arithmetic, so `[eax+0x10]` with
  eax = 0xFFFFFFFF reaches guest 0x10000000f instead of wrapping (test `fault_peel`); larger displacements and index registers are added in 32
  bits and wrap (`fault_wrap_big`, `fault_wrap_sib`). The reach past either end is therefore under 16 KiB plus the access size, and the harness
  surrounds the 4 GiB window with reserved PROT_NONE space (at least 1 MiB below, at least 4 GiB minus 1 MiB above, depending on the
  alignment of the reservation), so every access outside the window faults. Both i386 and (with `0001-x86_64-guestbase-sandbox.patch`) x86_64 are confined to their guest windows. The i386 audit is by tests, not exhaustive: string instructions, gathers and segment bases are untested.
- A Mach-O the mapper refuses makes the harness exit 70 (`macho_die_status`), the harness failure status that a guest cannot return.
- i386 requires a Mach-O image (flat images are x86_64 only) and exposes the BSD surface in `HandleSyscall32` / `bsd_call`, including exit 1, write 4 (fds 1, 2, and guest-opened fds), lseek 199 (fds 0, 1, 2, and guest-opened fds; the 64-bit offset is two dwords, the result is edx:eax), 32-bit `timeval`, and 108-byte `stat` (see the i386 guests section below).
- gmem: the mapper maps guest segments with gmem (4K pages on 16K host pages) and keeps PROT_EXEC away from the host (the JIT reads guest code as
  data). The harness checks syscall buffers and stack arguments with `gmem_check`. The JIT's own loads and stores are not checked: a 4K page that
  gmem leaves unmapped or read-only inside a populated 16K host page is still readable and writable by guest code (open item, GMEM.md).

## C library of the private libSystem (`src/startup/mldr/macos/libsystem/libc/`)

| Item | Source | Licence |
|---|---|---|
| string, stdlib (strtol family, strtod, qsort, bsearch, abs, atoi...), ctype, stdio (printf family, FILE over read/write), getenv and the few `src/math` and `src/multibyte` files they need (the list is `musl-files.txt`) | musl libc v1.2.5, commit 0784374d561435f7c787a555aeab8ede699ed298 (`https://git.musl-libc.org/git/musl`), fetched by `libc/fetch.sh` with a pin check, compiled by `libc/build_libc.sh`, never vendored | MIT, Copyright 2005-2020 Rich Felker, et al. (its `COPYRIGHT`). `src/stdlib/qsort.c` is the smoothsort of Valentin Ochs, an MIT-style licence in the file header. None of the other compiled files carries a different notice (checked by grep for "copyright" and "licen" over the list); the BSD, Sun and Arm notices of musl are in files this build does not compile (`src/regex`, most of `src/math`, `src/crypt`, `src/string/aarch64`) |
| `libc/patches/0001-printf-darwin-output.patch`, `0002-fdopen-ebadf.patch` | ours, applied to copies of `src/stdio/vfprintf.c` and `src/stdio/__fdopen.c` at build time (`%p` of null prints `0x0`, a NaN prints without sign or flag characters, `fdopen` of a closed descriptor fails with EBADF, all as the platform libc does) | MIT (same as the files they change) |
| `libc/shim/` (`features.h`, `locale_impl.h`, `syscall_arch.h`, `bits/*.h`), `libc/glue/` (`glue.c`, `setjmp.s`, `strerror.c`: see the strerror section below), `libsystem_malloc.c`, `libc/include/` (the guest-facing headers), `libc/build_libc.sh`, `libc/fetch.sh` | ours, written from the C and POSIX standards and from the public BSD system call interface (syscall and errno numbers, Mach-O and dyld conventions as in the sections above) and from probes on macOS 26.1; the errno table and open flags are the BSD values | GPL-3.0-only |

## strerror

`glue/strerror.c` is our own table for the Darwin errno numbers 0 to 107 (108 entries, numbering from the public BSD errno values), and `Unknown error: N` for
any other number. The earlier table, which copied the host's texts, is gone from the tree. The new wording was written after that table had been seen and then
varied; a second pass rewrote the entries that stayed close to it from the meaning of each errno (POSIX and the socket, NFS, RPC and stream interfaces). No
Apple source, binary or header text is used. The own entries are not meant to match the platform's.

27 entries keep the conventional phrase, because a named program prints or matches that exact string. `libc/strerror_kept.tsv` holds the same list;
`libc.sh` checks that `strerror` returns exactly these texts and that every row is in this file. The other 81 entries (including 0, "No error") are our own
wording, recorded as a golden list in `libc/strerror_own.tsv` that is compared only against our own table, never the host.

| errno | name | text | consumer (tool and where it prints or matches it) |
|---|---|---|---|
| 1 | EPERM | Operation not permitted | BSD `chflags` and `rm` on SIP-protected paths |
| 2 | ENOENT | No such file or directory | autoconf `configure` and libtool, GNU make, ssh (missing key or config file), git |
| 3 | ESRCH | No such process | bash `kill` builtin (`kill: (PID) - No such process`) |
| 5 | EIO | Input/output error | `cp` and `tar` on failed reads |
| 7 | E2BIG | Argument list too long | bash and make (`/bin/ls: Argument list too long`), the failure `xargs` exists to avoid |
| 8 | ENOEXEC | Exec format error | bash (`cannot execute binary file: Exec format error`) and make, for a script without a `#!` line |
| 9 | EBADF | Bad file descriptor | bash redirections (`5: Bad file descriptor`) and Python `OSError: [Errno 9] Bad file descriptor` |
| 12 | ENOMEM | Cannot allocate memory | bash and make (`fork: Cannot allocate memory`) |
| 13 | EACCES | Permission denied | ssh, scp and git (`Permission denied`) |
| 17 | EEXIST | File exists | `mkdir`, `ln` and git (`File exists`) |
| 20 | ENOTDIR | Not a directory | bash `cd` (`cd: x: Not a directory`) and `tar` |
| 21 | EISDIR | Is a directory | `cat` and `grep` (`grep: dir: Is a directory`) |
| 22 | EINVAL | Invalid argument | Python `OSError: [Errno 22] Invalid argument` |
| 24 | EMFILE | Too many open files | Python `OSError: [Errno 24] Too many open files` |
| 25 | ENOTTY | Inappropriate ioctl for device | bash startup (`cannot set terminal process group ... Inappropriate ioctl for device`), ssh and git without a terminal |
| 28 | ENOSPC | No space left on device | git (`write error: No space left on device`), Python, docker build logs |
| 30 | EROFS | Read-only file system | `touch` and `mkdir` under `/usr` on the read-only system volume |
| 32 | EPIPE | Broken pipe | Python `BrokenPipeError: [Errno 32] Broken pipe`; shell pipelines ending in `head` |
| 35 | EAGAIN | Resource temporarily unavailable | bash and zsh `fork: Resource temporarily unavailable` at the process limit |
| 54 | ECONNRESET | Connection reset by peer | curl (`Recv failure: Connection reset by peer`) and ssh |
| 60 | ETIMEDOUT | Operation timed out | ssh (`connect to host ... Operation timed out`) and Python `TimeoutError: [Errno 60]` |
| 61 | ECONNREFUSED | Connection refused | curl, ssh and `nc` (`Connection refused`) |
| 62 | ELOOP | Too many levels of symbolic links | `ls`, `find` and `readlink` (`Too many levels of symbolic links`) |
| 63 | ENAMETOOLONG | File name too long | git (`unable to create file ...: File name too long`) and `tar` |
| 65 | EHOSTUNREACH | No route to host | ssh (`connect to host ...: No route to host`) and `ping` |
| 66 | ENOTEMPTY | Directory not empty | `rmdir`, `mv` and git checkout (`Directory not empty`) |
| 92 | EILSEQ | Illegal byte sequence | `tr` and `awk` on invalid input (`Illegal byte sequence`) |

Behaviour notes: `strerror(0)` is "No error" (the host's text differs); an unknown number is formatted into one static buffer, so it is not thread-safe and the
next call overwrites it; `strerror_r` does not exist in the private libSystem, so nothing tests it. `libc/strerr_probe.c` asserts 108 non-empty, distinct entries,
the kept texts, the golden own texts and the `Unknown error: N` format; `libc.sh` mutates the table (dropped, repeated, changed, swapped and missing entries, the
unknown format) and requires each mutation to fail.

No Apple Libc, libmalloc, xnu or SDK header text is used: the guest-facing headers are our own text, and the build compiles
with `-nostdinc` against musl's headers plus our `libc/shim` (never the Xcode SDK). The test programs under
`src/startup/mldr/macos/dyld-port/libc/` are compiled twice from one source, once against our headers and libSystem and once with the
host's defaults as the D0 reference; the reference build is a test oracle, not a part of the library. musl is MIT, so the
combined dylib is distributable under GPL-3.0-only with musl's notice (added to `THIRD-PARTY-NOTICES.md`). musl's
`COPYRIGHT` lists code in other directories under other permissive licences (BSD-2-Clause TRE, msun-derived math, Arm
optimized-routines); none of it is compiled here, and adding such a file means reading its header first.

## Cross toolchain probe (`tests/mldr/macos/probes/toolchain/`)

Nothing is vendored. `toolchain/run.sh` fetches and builds into `build-macos/toolchain/`; the GCC leg runs only with `BUILD_GCC=1` (or a supplied `PPC_GCC`), otherwise ppc C falls back to a non-ABI LLVM smoke path. Guests are hand-written assembly stubs plus `int main(void) { return 7; }`.

| Item | Source | Licence |
|---|---|---|
| `as`, `ld64`, `dyldinfo` (also `ar` and other misc tools, built but unused) for ppc and i386 | `darlinghq/cctools-port` at 538a29944ca9140a32806fb7108aae1fe67b9f34, the gitlink Darling pins (Apple cctools and ld64 sources plus Darling's ppc support). Built user-local; only build files and the ppc stub and option code needed to diagnose two link failures were read | Apple Public Source License 2.0, GPL-incompatible: used as a separate external program, never linked or copied into this tree. Shipping it means APSL notices plus corresponding source including Darling's ppc changes (see Darling's `THIRD-PARTY-NOTICES.md`) |
| ppc C compiler (`BUILD_GCC=1`; needs Homebrew gmp, mpfr, libmpc, or GMP_PREFIX etc.) | GCC 16.2.0 from ftp.gnu.org, sha256 as in Darling's `tools/ppc-toolchain/versions.env`, `--target=powerpc-apple-darwin8 --enable-languages=c` | GPL-3.0-or-later |
| i386 objects, ppc fallback | Apple clang (installed Xcode); Homebrew LLVM 23.1.6, already on the machine | Apple tool use; Apache-2.0 with LLVM exceptions |

No Apple disassembly, binary or resource is used. The Xcode `ld` is run once as a tool for an optional comparison link. Apple's SDK headers were not read.

## Mach and bootstrap probe (`tests/mldr/macos/probes/mach/`, checked 2026-12-11)

No Apple binary was disassembled and no debugger was attached to one. No xnu source or header was opened during
this task (the xnu submodule is not checked out); the public SDK headers were grepped once and contain no
`mach_msg2`. (The toolchain section's "SDK headers were not read" concerns the cross toolchain.) The host-side tools
(`miniserver`, `e2_hostclient`, `e2_subset`, `capture`) compile against the SDK's `<mach/mach.h>` and
`<servers/bootstrap.h>`: compiled against, nothing copied. How each constant was obtained, all verified on macOS 26.1 arm64 by calling the kernel:
- Mach trap numbers (`mach_raw.h`): written from general knowledge of the public XNU numbering (numbers are facts),
  each then confirmed by a call that behaved as that trap should; unprobed ones are not listed.
- `mach_msg2` (trap -47), its option bits `0x400000000` / `0x200000000` / `0x1000000000` and the register layout:
  the bits were RECALLED from public APSL xnu, not observed to be defined anywhere; the layout of the registers was
  found by trial against the kernel (sends that were killed, sends that worked, bytes that arrived). Our own structs
  and names. The M0 table below says which observation re-confirms each recalled item.
- MIG ids 3409, 3410, 3418, 200: recalled from the public task and host MIG ordering, confirmed by reply ids,
  return codes and returned ports. Message layout (header, NDR, descriptors) is the documented public format.
- Launchd lookup message (XPC wire format) and its reply: the request was observed from the bytes a public-API
  client (`bootstrap_look_up` in host libSystem) sent to a port we served as its bootstrap port (`capture.c`: no
  debugger, no disassembly). The reply layout was observed ad hoc by dumping launchd's answer to our own request;
  it is consistent with the word scan in `lookup()`, and `capture.c` does not reproduce it. Type tags `0xf000 0x4000
  0x3000 0x9000 0xa000 0xd000`, magic `0x40585043`, version 5 and routine id `0x400000cf` come from those bytes only.
  Key ablation (`run.sh`) shows which request keys launchd needs.
Reproduce nothing from Apple text: structs and comments here are ours.

## Mach layer M0 (`libsystem/{mach_trap.h,libsystem_mach.c}`, `machsrv/`, checked 2026-12-14)

Clean-room as above: public SDK headers and black-box observation only, no xnu, launchd or libxpc source read, the APSL
`dyld-port/rt/rt_mach.c` is never included, linked or copied. `mach_trap.h` is written independently: the register
convention (`svc #0x80`, trap number negated in x16, result in x0) is a fact, observed by every probe in
`tests/mldr/macos/probes/mach/run.sh`.

| Item | Recalled or observed | Re-confirmed by |
|---|---|---|
| trap numbers -10 -12 -16 -18 -19 -21 -24 -25 -26 -27 -28 -29 | recalled from the public numbering | `e1_traps`: `vm_allocate_kr`, `dealloc_kr`, `mod_refs_drop_kr`, `insert_right_kr`, `port_construct_kr`, `names_distinct`; `tests/mldr/macos/libsystem_mach.sh` on our own wrappers |
| `mach_msg2` trap -47 | recalled | `e1_traps`: `send_kr=0`, `recv_payload=feedbeef` |
| option bit `0x400000000` (queue destination) | recalled | `e1_traps` loopback `send_kr=0`; `libsystem_machmsg.sh` (MACH_KILLS=1): leaving it off is SIGKILL (rc 137); a send to a name whose receive right is gone returns 0x10000010 |
| option bit `0x200000000` (kernel-object destination) | recalled | `e1_traps`: MIG reply id 3509 from the task port |
| option bit `0x1000000000` (vector form) | recalled, NOT confirmed: killed with our arguments (`killed v 137`) | not shipped in our header |
| header fields repeated in registers x2 to x5 and descriptor count and receive name in x5 | found by trial | `e1_traps` `recv_id`, `recv_payload` |
| bootstrap lookup request id `0x400000cf`, reply id `0x20000000`, XPC tags and magic | observed: bytes sent by a public-API client to a port we served (`capture.c`), and launchd's reply | `tests/mldr/macos/machsrv_unit.sh` fixture (228 captured bytes); its limits (names over 4096 bytes refused) are our own choice, not observed |
| guest lookup request keys (`handle`, `name`, `type` = 7, `domain-port` with one descriptor) | observed (see the lookup row); the real launchd needs handle, name, type (key ablation in `probes/mach/run.sh`), machsrv checks only the name | `libsystem_bootstrap.sh` |
| MIG id 3230 (`mach_port_kobject`) | NOT recalled: found by sending ids 3200 to 3260 from forked, alarm-bounded children to their own task port; 3230 returns the public API's type for queue (~0), task (2), thread (1), host (3); 3239 does too but with a longer reply (a variant) | `libsystem_machbs.sh` against `probes/mach/e3_kobject_id.c`; a semaphore (type 23) and a clock (25) are kernel objects too, so only ~0 means queue |
| MIG ids 3200 (`mach_port_names`) and 3201 (`mach_port_type`) | not recalled: found in the same id sweep (`e3_kobject_id.c` output: 3201 with a valid name answers rc 0 and the type bits 0x20000 for a receive right; 3200 with an argument is -304, without one it returns two out-of-line arrays plus counts). The scan uses 3200; types 0x10000 send, 0x20000 receive are the public `mach_port_type_t` values | `machlaunch_run.sh` via `rights_scan.c` |
| reply-port kind enforced by system service ports | observed with public APIs only: a message to a port launchd handed out (logger, notification_center) is SIGKILLed (rc 137) when its reply right is made from a plain `mach_port_allocate` receive port, and delivered (kr 0) with no reply port, with the thread reply port, or with a port from `mach_port_construct` with `MPO_REPLY_PORT` (0x1000, public `<mach/port.h>`). Cause: those destinations check the kind of reply port; our `mach_reply_port` trap gives a plain port | `machlaunch_run.sh` (`MACH_KILLS=1` for the kill) |
| BSD syscalls 2, 7, 202 (fork, wait4, sysctl) and the sysctl name `{1, 65}` (kern.osversion) | recalled | `libsystem_machbs.sh`: the self-test message carries the same string `sysctl -n kern.osversion` prints |
| MIG ids 3409 and 3410 (`task_get_special_port`, `task_set_special_port`) | recalled from the public task MIG order | `e1_traps` reply id 3509; `-304` for bad arguments |

## Guest dynamic linker probe (retired: `tests/mldr/macos/probes/dyld/probe.sh`)

| Item | Source | Licence |
|---|---|---|
| darling-dyld (fork of Apple dyld-852.2, `README.md` upstream URL), read from a local checkout, compiled but never vendored or copied | `darlinghq/darling-dyld` at 94acd892 | APSL-2.0 (`APPLE_LICENSE`). File set `git ls-files src dyld3 include darling` (c, cpp, h, hpp, S, mm), 159 files: 140 APSL-headed, 7 GPL-3.0 (`darling/src/macho_utils*.c*`, `darling/tests/{arm64-subtypes,dylib-arena}.c`, `include/mach-o/utils.h`, `src/DarlingArm64Subtypes.h`, `src/DarlingDylibArena.h`), 12 without either (Darling-authored without SPDX, Apple-origin `IMPCaches*` without APSL header, ppc files with another notice, and `include/mach-o/dyld_introspection.h`, written from memory of Apple's header: do not use) |
| headers read through absolute-path wrappers (not copied): `bsd/sys/{codesign,csr,reason,kdebug,mman,content_protection}.h`, `osfmk/{arm,machine}/cpu_capabilities.h`, `osfmk/kern/cs_blobs.h` | `darling-xnu` submodule | APSL-2.0 |
| same: `_simple.h` (APSL-2.0), `os/{lock,once}_private.h` (Apache-2.0) | `darling-libplatform` submodule | as stated |
| same: `CrashReporterClient.h` | Darling `src/duct/include` | no licence header (Darling tree), mirrors an Apple API |
| `libamfi.h`, `sandbox/private.h`, `corecrypto/*`, `libc_private.h`, `subsystem.h` stubs | generated by the retired `probe.sh` from the identifiers dyld uses; AMFI flag values are our own | GPL-3.0-only (ours) |

The probe, `tests/mldr/macos/probes/dyld/probe.sh`, was removed when `src/startup/mldr/macos/dyld-port/build.sh` superseded it; it wrote only to a work directory. No Apple binary or disassembly is involved. The probe objects were built
against about 230 SDK headers under Apple's SDK licence (not Darling's `-nostdinc` set) and are evidence of source
portability only: a shippable build must use Darling's header set. corecrypto source was not opened. The FSF lists APSL-2.0 as free but GPL-incompatible, so any dyld we ship stays a separate
program in its own directory (fetched at a pinned SHA, patches as separate APSL files) and is never linked into a GPL
launcher object. Needs legal review before distribution.

## GUI host bridge (`src/desktop-integration/macos-bridge/`)

| Item | Source | Licence |
|---|---|---|
| `dmfb.h`, `writer.c`, `bridge.m`, `check.py`, `layout_test.c`, `run.sh`, `mutate.py` | written for this fork; no Apple source, binary, disassembly or resource | GPL-3.0-only |

`bridge.m` is a client of public host API only: AppKit (`NSApplication`, `NSWindow`, `NSView`, `--show` only),
QuartzCore (`CALayer`, layer `contents`, `renderInContext:`), CoreGraphics (`CGImage`, `CGDataProvider`,
`CGBitmapContext`) and ImageIO (`CGImageDestination`, PNG), plus POSIX `open`/`mmap`/`posix_spawn`. It uses
no private WindowServer or CoreAnimation interface. `writer.c` makes raw BSD syscalls (open 5, mmap 197,
select 93, write 4, exit 1) with numbers and the `svc #0x80` convention (carry flag set on error) as in `src/startup/mldr/macos/libsystem/libsystem.s`, and links
only the libSystem load command host dyld requires; it does not link the private libSystem because that
has no open/mmap yet.

Protocol v1 (`dmfb.h`): a file created by the bridge (`O_EXCL`, mode 0600), mapped `MAP_SHARED` on both
sides. 16 KiB header (config written by the bridge, frame fields by the guest), then the BGRA8
premultiplied framebuffer at offset 16384. The guest release-stores `seq_ready` after the pixels; the
bridge acquire-loads it, validates, copies, then stores `seq_ack`. The input ring (64 x 32-byte events,
bridge writes `ring_head`, guest writes `ring_tail`) has its layout fixed and is unused until input is wired.
The bridge keeps its own copy of the config and re-checks every header field and every frame field once
per frame; guest-declared dirty rects are validated and are the only region copied after the first frame.
A guard range after the mapping makes an overrun fault, and a SIGBUS from a guest that truncates the file
is turned into a rejection (only a fault inside the mapping is recovered; others keep the default action).
At exit the shm path is unlinked only if it still names the created inode; that narrows, not closes, the
stat/unlink race. An equal `seq_ready` after a rejected one is accepted: it replays the guest's own
content, a spurious ack is harmless, and the lockout analysis (known-issues.md) is unchanged. The bridge copies each frame (no direct `CGDataProvider` over the mapping):
that gives memory safety and a stable `CGImage`, not an atomic snapshot, so a guest writing pixels
during the copy can produce a torn frame. The guest process inherits only stdio. Offscreen mode (`--render-to`, `--dump-bgra`) never creates a window or an NSApplication.

Usage: `dmac-bridge --help`; the writer is `writer SHM_PATH [small]` (`-DDMW_HOSTILE`: `writer SHM_PATH CASE`).
`src/desktop-integration/macos-bridge/run.sh` writes under a fresh `build-macos/gui/run.*` directory per run and deletes nothing.

## x86_64 guests on the private libSystem (`tests/mldr/macos/x86guest/`, `src/startup/mldr/macos/libsystem/libsystem_x86_64.s`)

No new third-party code; the FEXCore pin is unchanged. Sources: the public Darwin x86_64 syscall convention
(`syscall`, rax = 0x2000000 | BSD number, arguments rdi rsi rdx r10 r8 r9, carry flag plus errno in rax on failure),
public x86-64 opcode encodings (the three-instruction start glue in `fex_host.cpp`), the public Mach-O and dyld start
contract (argc, argv, envp, apple[] with `executable_path=`), and black-box runs on macOS 26.1 arm64. BSD numbers equal
the arm64 ones (select 93 as the nanosleep carrier is the same call that arm64 uses); no Apple binary, disassembly or
resource was read. `libsystem_x86_64.s`, `libSystem_x86_64.tbd`, `tests/mldr/macos/x86guest/*` are our own text, GPL-3.0-only.
`strip_dep.py` already accepts any thin 64-bit Mach-O (header magic only), so it needed no change for x86_64.

Parity with the arm64 libSystem's syscall subset (the 36 pass-through calls, pipe, sched_yield, getcwd, nanosleep, `__error`; arm64 exports more, with the C library), checked by
exact set in `x86guest/run.sh`. The System V ABI passes variadic arguments (open's mode, fcntl's and ioctl's argument, openat's mode) in the
registers a fixed argument would use, so those stubs are plain forwards. `pipe` returns the second descriptor in edx, `sched_yield` is the
Mach trap `swtch_pri` (class 1, trap 59, the only trap the harness forwards), `kill` and `gettimeofday` add the kernel's third argument (POSIX flag 1, no
`mach_absolute_time` pointer 0). `stat`, `fstat` and `lstat` are BSD 338 to 340, the 144-byte 64-bit-inode `struct stat`. The harness copies the
host's own `struct stat` for x86_64 (same ABI as the host's arm64 one; a `static_assert` pins its size and field offsets, written from the public header's
field order), so no translation exists to get wrong. The same `libsystem_bsd.c` runs as the x86_64 guest and as an arm64 reference on the host libSystem
and the two outputs must be identical.

fex_host usage: `fex_host [--mode i386|x86_64] [--libsystem DYLIB] [--alarm SECONDS] IMAGE [GUEST ARGS...]`. IMAGE is a flat
x86_64 image or a Mach-O mapped through gmem; a Mach-O (either width) is bound against DYLIB and gets argv, a start vector and BSD
syscall forwarding. Both x86_64 (via `patches/0001-x86_64-guestbase-sandbox.patch`, above) and i386 are confined to their guest windows and `PROT_NONE` guards.

Findings (checked by `tests/mldr/macos/x86guest/run.sh`):
- The x86_64 classic binder opcodes are the arm64 ones; the differences are in the mapper rows, not the opcodes. ld64 puts
  stub pointers in `__DATA_CONST,__got` (read-only after binding, `SG_READ_ONLY`), with `-bind_at_load` there are no
  lazy binds and `dyld_stub_binder` is only a bound import. The binder writes guest memory at `host_base + guest address`
  and re-protects through gmem (4K pages, X never reaches the host) for the x86_64-fex row.
- Guests are PIE: the mapper slides them to 34 GiB and libSystem to 35 GiB (guest addresses); rebases are mandatory (a
  skipped rebase crashes the io guest). Segment alignment is 4K, a 16K host page holds up to four guest segments.
- FEX's JIT call/return predictor needs `State.callret_sp` set (FEX's ThreadManager starts it a quarter into the stack);
  the first harness left it 0, which only showed once a guest executed `call`.
- Harness limits: the fd policy is bookkeeping, not a boundary. Guest fds are the stdio fds plus fds the guest opened
  (a static table of 256); `open` paths are unrestricted except `/dev/fd` entries (below).
  Flat guests keep the old surface (exit, write, mprotect); the rest is for Mach-O guests. mmap hands out addresses from
  a bump area (no reuse): 4K aligned, 16K aligned and rounded for MAP_SHARED (gmem maps shared files in whole host pages).
  MAP_FIXED checks alignment, file offset and the fd (regular file, access mode) before it replaces the old range; X never
  reaches the host, so no W+X union. A host resource error after the unmap (e.g. ENOMEM) still loses the old range. W+X is refused. mprotect rounds a length up to 4K and accepts 0. A
  pointer into an in-window page gmem has not mapped (or lacks the access) gives EFAULT. Out-of-window or wrapping
  ranges exit 70: that is the window check, not a length clamp; length 0 never looks at the pointer. `select` is accepted
  only as a pure timeout; everything else exits 70. For x86_64, JIT loads and stores are confined to the 64 GiB window by `patches/0001-x86_64-guestbase-sandbox.patch` (see Harness notes above), though the fd policy itself remains a compatibility layer.
  The pass-through calls keep the fd policy: guest fds only (stdio for the reading calls), `dup2` may not replace a host fd the guest
  did not open nor a stdio fd, no flag change (`F_SETFL`, ioctl `FIONBIO`, `FIOCLEX`, `FIONCLEX`) reaches the harness's stdio file descriptions (fd 0 to 2 and any guest dup of them, tracked through `dup`, `dup2` and `F_DUPFD`), `open` and `openat` refuse (EACCES) any path whose directory is `/dev/fd`, resolved through `realpath`, a relative path, a directory fd and symlinks (so `/dev/stdout`, `/dev/stdin` and `/dev/fd/N` give no second handle on a description or on an inherited host fd; a hard link or a bind of those nodes elsewhere is not detected), and only the listed commands (DUPFD, DUPFD_CLOEXEC, GETFD, SETFD, GETFL, SETFL,
  GETPATH) and ioctls (FIONREAD, FIONBIO, FIOCLEX, FIONCLEX, TIOCGWINSZ) exist; others exit 70. `kill` takes the POSIX form only and signals
  only the harness's own pid (signal 0 probes any pid); anything else is EPERM, including a nonexistent pid, where the kernel would say ESRCH. These limits keep stray calls off the host; they are not a boundary.
- differential against the host libSystem builds of the same sources runs only with `RUN_X86_ROSETTA=1` and an installed Rosetta
  (used here only as a reference oracle); the default run skips it with a loud message.

## i386 guests on the private libSystem (`tests/mldr/macos/i386guest/`, `src/startup/mldr/macos/libsystem/libsystem_i386.s`)

No new third-party code; the FEXCore pin and the cctools-port pin are unchanged. Sources: the public Darwin i386 syscall
convention (`int $0x80`, eax = BSD number, arguments on the stack above a dummy return slot, 64-bit `off_t` as two words
with the result in edx:eax, carry flag plus errno in eax on failure), the public Mach-O format, public x86 opcode encodings
(the five-instruction i386 start glue in `fex_host.cpp`), and black-box runs of the open ld64 (cctools-port 538a2994,
built by `tests/mldr/macos/probes/toolchain/run.sh`) and of the harness on macOS 26.1 arm64. BSD numbers are the x86_64 ones without the class
prefix. No Apple binary, disassembly or resource was read. `libsystem_i386.s`, `libSystem_i386.tbd`, `tests/mldr/macos/i386guest/*` are
our own text, GPL-3.0-only. The ld64 built here has no TAPI support, so guests link against our dylib itself and the
`.tbd` is only compared with the dylib's exports (it is the text a TAPI-capable linker would take).

Findings (checked by `tests/mldr/macos/i386guest/run.sh`):
- With `-macosx_version_min 10.6` the open ld64 emits `LC_DYLD_INFO_ONLY` for i386, so the 64-bit opcode interpreter is
  reused; with `-bind_at_load` there are no lazy binds and no `__IMPORT` segment (stubs are `__TEXT,__symbol_stub`, a `jmp`
  through `__DATA,__la_symbol_ptr`). `LC_UNIXTHREAD` carries the entry; executables are fixed-address (non-PIE, text at 4 KiB)
  unless `-pie`.
- Differences from the 64-bit binder: 4-byte slots and strides, 12-byte `nlist` (value at offset 8, 4 bytes), `segment_command`
  (32-bit) already read by the mapper, pointer sums above 4 GiB refused. A PIE executable (or any dylib that calls another
  dylib) also needs `REBASE_TYPE_TEXT_ABSOLUTE32` rebases: the stubs hold absolute addresses. The binder makes the segment
  writable through gmem for the run and restores it afterwards (text slots may be unaligned). QUIRK (tier 2, observed in ld64
  512.4 output of `io_pie`): its 16-byte i386 rebase stream has no final DONE. Only that shape is accepted (rebase stream,
  4-byte image, length a multiple of 4); the bind stream gets the same rule when guests with many imports showed the same shape (the
  `nodone` guest: length 4k, no DONE, accepted after an action opcode; `craft.py nodone` fails unless it still has that shape, and `cutbind`
  refuses a cut at a multiple of 4 so its negative stays a negative). Every other bind stream seen (hello, io, ptrs) ends with DONE.
  Residual risk: a bind stream cut at a multiple of 4 right after an action opcode looks exactly like ld64's own 4k stream, so it cannot be told apart
  and is accepted; the binder writes stay bounded by the segment checks, so a cut stream can only leave the guest's own imports unbound.
  Residual risk: a rebase stream cut at a 4k opcode boundary is indistinguishable from that shape and is accepted. The binder
  writes stay bounded by the segment checks, so it can only break the guest itself (tests `io_cut8`, `io_cut4`).
- The harness runs i386 Mach-O guests like x86_64 ones: the same BSD forwarding code behind `bsd_call` (both widths decode
  their arguments to the x86_64 register order), a start vector, and a 32-bit frame `[glue][argc][argv][envp][apple]` so the
  entry is called as cdecl `main`. Glue is `push eax; push eax; mov eax,1; int $0x80`. The i386 mmap area is 1 GiB to 2 GiB,
  the stack 2.75 GiB, a slid executable 2 GiB, a slid dylib 3 GiB (one image per 1 GiB step). `select` reads a 32-bit `timeval`;
  `stat`, `fstat` and `lstat` copy the host's `struct stat` field by field into the 108-byte i386 layout (see the parity paragraph below).
- `sysenter` (`0F 34`) is translated in 32-bit mode (above); our BSD `libsystem_i386.s` stubs still use `int $0x80`. `int $0x81` is routed to the i386 Mach trap handler via `patches/0003-i386-int81.patch` (unsupported trap numbers fail closed with exit 70, test `int81`); `int $0x80` with negative eax stays refused with exit 70 (`machtrap`); `int $0x82` stays a guest exception, also exit 70 (`int82`).
- Both x86_64 (via `patches/0001-x86_64-guestbase-sandbox.patch`) and i386 are confined by their guest windows and `PROT_NONE` guards (at least 1 MiB below and
  4 GiB - 1 MiB above); `region check` shows no host module in the window.
- the differential run against the host libSystem is not possible: the host has no i386 libSystem or runtime, and Rosetta is x86_64
  only. The reference is the arm64 build of the same `libsystem_bsd.c` (`-DNARROW`, no 4 GiB check, no `sched_yield`): the i386 guest's output
  must equal it line for line.

Parity with the arm64 libSystem's syscall subset: 35 of its 36 calls (no `_sched_yield` on i386; `swtch_pri` and the minimal Mach trap subset use `int $0x81`, tested by `tests/mldr/macos/fex_i386_mach.sh`).
Arguments are the stack words after the dummy return slot (variadic ones too: cdecl), 64-bit `off_t` in `lseek`, `pread`, `pwrite` and `mmap`
is two words (low first); `kill` and `gettimeofday` push the kernel's third word, `pipe` returns edx:eax, `getcwd` is open, `fcntl(F_GETPATH)`
and close behind a local buffer as on arm64. `stat` is BSD 338 to 340 with the 108-byte layout below.

Struct layout (i386 `struct stat`, 64-bit inode): written from the public header's field order (dev, mode, nlink, ino, uid, gid, rdev, four
`timespec`, size, blocks, blksize, flags, gen, lspare, qspare[2]) with the i386 ABI's 4-byte alignment of 8-byte members: dev 0, mode 4, nlink 6,
ino 8, uid 16, gid 20, rdev 24, atime 28, mtime 36, ctime 44, birthtime 52, size 60, blocks 68, blksize 76, flags 80, gen 84, lspare 88, qspare 92,
total 108; `time_t` is 32 bits. There is no i386 kernel here to check this against: the guest's own declaration is compiled by clang for i386 with
a `_Static_assert` on the size, the harness translation is compared field by field against the host's stat of the same file (a fixture with a
distinct value in nearly every field: gen, lspare, qspare and, for a regular file, rdev are zero on this host, and the inode is checked with a second file whose inode needs 64 bits), and each offset has a mutation probe. If a real i386 kernel disagrees on the alignment, `kSt32*` in `fex_host.cpp`
and `struct st` in `libsystem_bsd.c` are the two places to change.

## ppc guests on the private libSystem (`tests/mldr/macos/ppcguest/`, `mldr` ppc row)

No new third-party code; the engine pin and the toolchain (GCC 16.2, cctools-port ld64 at Darling's pin) are unchanged.
Sources: the public Darwin ppc syscall convention (`sc`, r0 = BSD number, arguments r3 up with a 64-bit off_t in two
registers, CR0.SO plus errno in r3 on failure, success returns one instruction later), the public PowerPC register
and Mach-O header layouts (big-endian fields, PPC_THREAD_STATE flavor 1 with srr0 first), the public Darwin start
contract, the Darwin out-of-line register helpers that gcc emits (`saveGPR`, `restGPR`, `restGPRx`, written fresh in `crt_ppc.s`
from the calls gcc generates, no documentation cited), and black-box runs of our own toolchain output. The syscall numbers equal the arm64 and x86_64
ones. No Apple binary, header, disassembly or resource was read. `libsystem_ppc.s`, `crt_ppc.s`, `sys_ppc.h`, the
guests and `ppcg_host.c` are our own text, GPL-3.0-only; `macho_arch_ppc` and the big-endian and 32-bit slot code in
`macho_map.c` and `binder.c` are written fresh (not copied from Darling's loader).

Findings (checked by `tests/mldr/macos/ppcguest/run.sh`):
- Route to a bound ppc guest: the open ld64 emits `LC_DYLD_INFO_ONLY` (compressed rebase and bind) for ppc when run with
  `-macosx_version_min 10.6`, so the existing opcode binder was generalized (32-bit big-endian slots, 12-byte nlist,
  pointer-scaled skips) and no classic relocation binder was written. At 10.5 and below ld64 emits the classic format
  (relocations, indirect symbol table, `__picsymbolstub1`), which this binder does not read.
- Limit: at 10.6 or later the same ld64 aborts (assertion in its ppc stub pass) as soon as an image calls an imported function
  by name, because ppc has no compressed-info stubs. Data-pointer imports work, so guests here reach libSystem through
  bound pointer slots (`sys_ppc.h`). A stock classic ppc binary (stubs, lazy binding) needs the classic binder; it is not built.
- QUIRK (marked in `macho_map.c` and `binder.c`): this ld64 writes rebase and bind streams without the final DONE opcode; the
  stream size ends them, accepted on the ppc row only after an action opcode (stricter than the i386 rebase-only rule). A ppc stream cut exactly at an action boundary is accepted and can only damage the guest itself (no host effect); the pinned counterpart of the i386 `io_cut8` and `io_cut4` is `bind_size_15` in `tests/mldr/macos/ppcguest/run.sh` (the guest then dies on its unbound imports). Pinned by `tests/mldr/macos/ppcguest/run.sh` (the dylib's rebase stream) and a mutation probe.
- ld64 for ppc has no tapi here, so the guests link against our dylib itself, not a `.tbd` stand-in; our dylib has no
  dependency, so no load command needs stripping. Apple's `otool` misreads ppc dylibs; `machofacts.py` and the cctools
  `nm` and `dyldinfo` are used instead.
- Layout: guests link with a 16K `__PAGEZERO` so the first 16K host page of the window stays unmapped and a null
  dereference faults; the dylib slides to 2 GiB. Segments are 4K aligned and go through gmem. Loads and stores by the
  engine are unchecked (unlike x86_64 and i386 on FEX): only syscalls consult the gmem table, and this is a compatibility layer, not a sandbox.
- Harness surface (`ppcg_host.c`): exit, read, write, open, openat, close, unlink, chdir, access, the id calls, kill, dup, dup2, pipe, ioctl,
  fcntl, gettimeofday, pread, pwrite, stat, fstat, lstat, getpid, lseek, mmap (anonymous and private files, no
  MAP_FIXED, no MAP_SHARED), munmap, mprotect, select as a pure timeout, and the Mach trap `swtch_pri` (r0 = -59, no skipped instruction). Everything else,
  and exit status 70 or above 255, exits 70. The fd, kill, ioctl and fcntl limits are those of the x86_64 harness above. The nanosleep carrier and the lseek/mmap register pairs (r3:r4 result, r8:r9 offset) are our own contract
  with the stub file; there is no ppc host here to compare against, so a differential run is not possible.

Parity with the arm64 libSystem's syscall subset (ppc): the same 36 calls. Variadic arguments are in r5 and up as for fixed ones. `kill` and `gettimeofday` load r5
(1 and 0). `pipe` returns r3:r4 and `getcwd` keeps its state in r28 to r31 (`stmw`). `stat`, `fstat` and `lstat` are BSD 188 to 190 and fill the
96-byte `struct stat` of the ppc SDK (32-bit inode, no birth time), big endian: dev 0, ino 4, mode 8, nlink 10, uid 12, gid 16, rdev 20, atime 24,
mtime 32, ctime 40, size 48, blocks 56, blksize 64, flags 68, gen 72, lspare 76, qspare 80. Every offset is a multiple of its size, so alignment
rules (4 or 8 for 8-byte members) cannot change it; what cannot be checked without a ppc kernel is that `stat` on ppc is this legacy layout and not
a 64-bit-inode one: the 64-bit-inode ppc layout (BSD 338 to 340) is not offered because its alignment is not established. A host inode above 32 bits
is EOVERFLOW. The ppc `struct stat` is compared field by field against the host's for a fixture file (no birth time, so those two lines are left out of
both outputs). The harness has no MAP_SHARED and no MAP_FIXED (as before), so the shared-mapping checks of `libsystem_bsd.c` are compiled out for ppc.

## Guest dyld, stage 1 (`src/startup/mldr/macos/dyld-port/`, checked 2026-12-12)

The guest dyld is Darling's `darling-dyld` (dyld-852.2, APSL-2.0), built as its own freestanding program
(`-dylinker -nostdlib`, no dylib dependency). The GPL launcher (`launch.c` with `src/startup/mldr/macos/`) only maps it and
jumps to its entry, as the kernel would; it links none of the dyld program's files. Nothing APSL, LLVM or BSD is
copied into this repo: `fetch.sh` fetches each source at an exact SHA into `build-macos/dyld/ext` (no `git
submodule` command), and our changes to dyld are a patch file applied to a copy.

**Licence split.** Everything compiled or linked into the dyld binary is SPDX `APSL-2.0`, because one
binary cannot mix GPL-3.0 and APSL-2.0 code (the FSF treats them as incompatible): `rt/`, `shim/`,
`shim-sdk/` (headers and stubs the dyld sources are built against) and `patches/` (a modification of APSL code,
so APSL-2.0 whatever the header says). GPL-3.0-only stays on `launch.c`, `hello.c`, `mkguest.py`,
`sysroot.py` and the shell scripts, which end up in no distributed dyld. **Before any distribution:** a dyld
binary must be offered under APSL-2.0 terms, with the exact fetched sources plus our patch and rt files
available (APSL-2.0 sections 2.2(c) and 2.3: source of Externally Deployed Modifications, and a notice with where to get the source). Section 2.2(b) also wants the Exhibit A notice and a change notice in each modified file; our `rt/` and `shim/` files carry only an SPDX line, and `darling-dyld` itself contains 7 GPL-3.0-headed files (`DarlingDylibArena.h` among them) that are compiled into dyld. **Flag for legal review.** `rt/rt_sys.c` uses `SYS_*` numbers and
`rt_mach.c` Mach trap numbers from `osfmk/mach/syscall_sw.h` for the register convention only.

| Input | Licence | How used |
|---|---|---|
| `darling-dyld` 94acd892 (loader, `dyldStartup.S`, `glue.c`) | APSL-2.0 | compiled from the fetched copy with `DARLING` defined |
| `darling-libplatform` d5342b32 `src/simple/{string_io,getenv}.c` | APSL-2.0 | compiled for `_simple_*`; its headers are read |
| `darling-xnu` 88f3e1a5, `darling-Libc`, libpthread, libdispatch, libmalloc, `darling-cctools`, `darling-architecture`, `darling` (basic-headers, libm, sandbox headers) | APSL-2.0 and BSD | headers only, through `sysroot.py` (Darling's own SDK symlink tree re-pointed at these checkouts) |
| `darling-libcxx`, `darling-libcxxabi`, `darling-libunwind` 19.1.7 | Apache-2.0 with LLVM exception | libc++ headers; libc++abi, libunwind and `stdexcept.cpp` compiled into static archives linked into dyld |

Corecrypto source and headers were not opened (Darling `AGENTS.md` section 5); with `DARLING` defined
`MachOLoaded.cpp:800` skips the digest, so `shim/corecrypto/*.h` are empty. The dyld build (`HDRS=darling`, the
default) reads no header from the Xcode SDK: the objects' dependency files are checked for the SDK path. It
does read the toolchain's own compiler headers (`__stdarg_*`, `stdarg.h`, `stdbool.h`, `stdatomic.h`,
`ptrcheck.h`, from the Xcode clang resource dir), and it is compiled and linked with Xcode's clang and ld.
`HDRS=sdk` builds against the Xcode SDK, for comparison only. The launcher and test guests are built with
the Xcode toolchain and link the SDK's libSystem `.tbd` stub, because the host kernel only starts such a
binary; the guest never loads it. No Apple source other than the APSL-licensed open-source releases above was
read, and no Apple binary or disassembly was used.

## Guest dyld, stage 2: dependencies from a private root (`src/startup/mldr/macos/dyld-port/`, checked 2026-12-12)

Licence duties are those of stage 1. New files: `patches/0002-confine-loads-to-the-root.patch` is a modification of the
APSL-2.0 `src/dyld2.cpp` and is APSL-2.0 (SPDX line in its header); it is applied to the fetched copy and nothing from
`darling-dyld` is copied into this repo. `launch.c` (`--root`), `deps.sh`, `deps_lib.c`, `deps_chain.c`, `deps_ctor.c`, `deps_regions.py`
and `deps_lldb.py` are GPL-3.0-only and end up in no dyld binary: they build and run test guests and read lldb's view of the
launcher process. No new input is fetched, no new `rt/` or `shim/` file was needed, and the `build.sh` header probe still
rejects any GPL header in the dyld objects.

Sources: the pinned `darling-dyld` loader code (the `DYLD_ROOT_PATH` handling and the load phases in `dyld2.cpp`, read to place
the patch), the public Mach-O file format, `lldb`'s public scripting interface, and black-box runs of our own guests on macOS
26.1 arm64. The private libSystem under test is the clean-room arm64 one of `libsystem/`. The test dylibs and guests are our
own C. Nothing from Apple binaries, disassembly, class-dump or resources was used; the host's `/usr/lib/libgmalloc.dylib` is
only named and refused, as the leak target of the negative tests: a path outside the root is refused before any open, but a symlink or `..` that starts under the root and leaves it is opened (never mapped) so its real path can be checked.

APSL-2.0 section 2.2(c) notice: `patches/0001-start-glue-without-libsystem.patch` and `patches/0002-confine-loads-to-the-root.patch` modify `src/dyld2.cpp` of `darling-dyld` 94acd892; each patch header carries the SPDX line, what changed and the modification date (2026-12-12).

## Guest dyld, stage 3: lazy binding and the libdyld handshake (`src/startup/mldr/macos/libsystem/libsystem_dyld.c`, `dyld_stub_binder` in `libsystem.s`, `src/startup/mldr/macos/dyld-port/lazy*.{sh,c}`, checked 2026-12-12)

**Licence split, flagged for legal review (this part is not a clean-room derivation).** Our private libSystem is GPL-3.0-only and
must hold no APSL-2.0 dyld code. The libdyld side that dyld expects (the `__dyld` slot, `_dyld_func_lookup`,
the helper table, malloc, atexit, exit) is our own code, but it was written after reading the APSL-2.0 darling-dyld headers and
sources at the pinned SHA, from the interface facts below. No APSL text, comment, label or file was copied, and no APSL object is
linked into libSystem. One place follows the APSL source closely and is the one to review:

- `dyld_stub_binder` (arm64) is no longer in this list: the earlier version followed the APSL block's instruction order and was removed and rewritten clean-room (section "Clean-room dyld_stub_binder (2026-12-12)" below).
- The helper table has the APSL field order and function signatures (a fixed interface), and several member names coincide with
  the header's where the interface leaves no other natural name (`version`, `malloc`, `free`, `cxa_atexit`, `malloc_size`,
  `cxa_finalize`, `vm_alloc`, `mmap`, `cxa_finalize_ranges`, and the `{addr, length}` range struct); the others are our names.
  22 fields: the version word and 21 function or glue pointers. Code, comments and structure around it are ours.

Nothing in `src/startup/mldr/macos/dyld-port/` that enters the dyld binary changed: no new `rt/`, `shim/` or patch file. `lazy.sh` and the
`lazy_*.c` guests are GPL-3.0-only and end up in no dyld binary.

Interface facts taken, and where they were read (darling-dyld, `src/`):

- Helper table: `struct LibSystemHelpers`, versions 1 to 13, 22 fields in this order: version, acquire/release global lock,
  dlerror buffer getter, malloc, free, cxa_atexit, shared-cache missing/out-of-date hooks, initializer lock acquire/release,
  pthread key create/set, malloc_size, pthread getspecific, cxa_finalize, startGlueToCallExit, has-dlerror-buffer, isLaunchdOwned,
  vm_alloc, mmap, cxa_finalize_ranges (`dyldLibSystemInterface.h`). Registered by calling `__dyld_register_thread_helpers` found
  through `_dyld_func_lookup` (`dyldAPIs.cpp`, the `dyld_funcs` name table and `registerThreadHelpers`).
- When dyld considers libSystem initialised: the image at `/usr/lib/libSystem.B.dylib` may run an initializer before
  `libSystemInitialized` is set, and the flag is set when the helper pointer goes from NULL to non-NULL during an initializer
  (`ImageLoaderMachO.cpp`, `doModInitFunctions`, both `__mod_init_func` and `__init_offsets`; `doImageInit` for `-init`).
- The `__DATA,__dyld` section: word 0 is the lazy binder (unused on arm64), word 1 receives dyld's lookup function when the section
  is larger than 8 bytes; a section larger than 16 bytes makes dyld also read program variables from it. dyld refuses the section in
  a dylib other than libdyld built against SDK 10.14 or later with minimum OS 10.8 or later, so our libSystem is linked with SDK
  version 10.13 (`ImageLoaderMachO.cpp`, `setupLazyPointerHandler`, `DATAdyld`).
- Lazy binding: the linker's stub helper pushes (lazy info offset in x16, image cache in x17) as [sp] and [sp+8] and enters
  `dyld_stub_binder`; dyld's `__dyld_fast_stub_entry(cache, offset)` returns the target (the binder itself: see the clean-room section).
- `startGlueToCallExit` is the address main (LC_MAIN) returns into, with main's status in x0 (`dyld2.cpp`, uses of `startGlue`).
  dyld registers its static-terminator runner with the helper `cxa_atexit` (dso and argument NULL) after the initializers
  (`dyld2.cpp`, `initializeMainExecutable`).
- `dyld_func_lookup` fills only names listed in dyld's own table; a missing lazy symbol is reported by dyld itself
  (`ImageLoaderMachOCompressed.cpp`, `doBindFastLazySymbol`): `Symbol not found` and an abort, tested.

Not used: any Apple binary, disassembly, class-dump, resource, or libdyld/libSystem source other than the APSL headers and sources
named above (read only). Behaviour was checked by black-box runs of our own guests.

## Clean-room dyld_stub_binder (2026-12-12)

`dyld_stub_binder` in `libsystem/libsystem.s` (arm64) was rewritten by an agent that had read no APSL-2.0 dyld source (no
`dyld_stub_binder.S`, no fetched dyld tree, no `rt/` stub) and had not opened the previous binder's instructions or its history.
The previous implementation, whose instruction order matched an APSL file, is removed from the tree (it stays in git history).

**Exposure, stated plainly.** While locating the binder the author saw the first 12 characters of two leading comment lines of the
previous binder and, in one later `sed` view, the first 50 characters of the same two lines; no instruction text. It also read
`nm` output of our own `libsystem_dyld.o` to learn the data symbol `libsystem_fast_stub_entry`. This is not a fully blind rewrite.

**Resemblance finding.** The first version of this rewrite (commit 4bdac53c0) was reviewed against the previous binder and found
identical to it in slot map, 208-byte frame, prologue sequence and result handling, with only cosmetic differences, i.e. closer to
the previous binder than to the APSL block (the author had not seen either; the ABI constrains the shape strongly). The second
version changed every unforced choice below. Independence therefore rests on the author's inputs, not on the code looking different.

ABI-forced (the same in any correct binder): x0-x7 and x8 and the whole of q0-q7 are saved and restored around the call; sp stays
16-byte aligned; the lr must be saved across the call; the stub helper's pushed pair sits at [sp] (offset) and [sp+8] (cache) on
entry; the target is reached by an indirect branch through a scratch register (x16 or x17) after the 16-byte pair is dropped.

The author's own choices (second version): a single `sub sp, sp, #224` frame instead of a pre-pushed fp/lr pair; the fp/lr record at
the bottom, then q0-q7 at 16, then x0-x7 at 144 and x8 at 208; stores in x8, x, q order and loads in q, x order; the pair read with one
`ldp x1, x0, [sp, #224]` from sp (no frame-pointer-relative loads); the resolver pointer in x10; the result held in x17; one
`add sp, sp, #240` dropping the frame and the pair together. A null `libsystem_fast_stub_entry` now faults in the `blr` (it is not guarded).
The binder's first comment line in the earlier version opened with words that overlapped the comment text the author had seen; it was rewritten from scratch. arm64e and pointer authentication are not supported by this binder or by this libSystem.

Inputs used, and only these: the Mach-O lazy-binding layout as publicly documented (`__DATA,__la_symbol_ptr`,
`__TEXT,__stub_helper`, the helper pushing an (offset, cache) pair and entering the binder, the binder tail-jumping to the target);
AAPCS64 (x0-x7 and q0-q7 carry arguments, x8 the indirect result, x16/x17 scratch, 16-byte sp, frame record (x29, x30)); the SDK
headers `mach-o/loader.h` and `mach-o/dyld.h`; this repo's own libSystem outside the binder; black-box runs of our own guests (which
slot holds the offset and which the cache was settled by running: the swapped-argument mutation fails). No Apple binary or
disassembly, no Darling dyld source.

Probes: `lazy.sh` guests pass x0-x8 and full 128-bit q0-q7 through a lazy call; `lazy_binder.c` calls the binder directly after a
resolver stub that clobbers x0-x17 and q0-q7 and checks every register, sp and the jump to the target. Mutations that must fail:
arguments swapped, result register, q not saved, q or x8 or x not restored (including q2/q3 only), restored as d registers, x1, x8, pop.

### x86_64 and i386 (2026-12-12, second author)

The `dyld_stub_binder` stubs in `libsystem/libsystem_x86_64.s` and `libsystem_i386.s` were replaced by a second agent that had not
read any APSL-2.0 dyld source (no `dyld_stub_binder.s`, no fetched dyld tree, no `rt/` stub), not the arm64 binder, and not the
previous x86_64 or i386 binders or their history. These two stubs never resolve anything: guests link `-bind_at_load`, there is no
guest dyld and no resolver pointer in these images (`nm` of the built objects lists only the 13 stubs and the binder, no undefined
symbol), so lazy binding does not exist on these arches and none was invented. The new stub is fail-loud: it writes
`dyld_stub_binder: lazy binding is not supported` to fd 2 and exits 71.

Sources consulted, and only these: the System V x86_64 and i386 ABIs and the BSD syscall convention already written in the headers of
the same two `.s` files (lines before the stub: rax = 0x2000000 | n, `int $0x80` with a dummy return slot), write (4) and exit (1), `clang`
and `nm` runs on the built objects, `dwarfdump --debug-line` of the objects (used to find which source lines belong to the old stub
without printing them), and the repo's own test scripts and `PROVENANCE.md`.

Exposure, stated in full: the line mapping showed that each old stub was a single instruction at its label. While replacing the
body, the first `git diff` printed the unrelated error-tail code (`Lseterr`) that follows each stub (a line-range mistake deleted it;
it was restored byte for byte, the diff shows no deleted line). `git diff` aligned the old one-line body with an identical
trap instruction in the new code, so the old body is known to be a trap instruction and nothing more. No Apple source, binary or
disassembly was opened. `ppc` (`tests/mldr/macos/ppcguest/libsystem_ppc.s`) has no `dyld_stub_binder` at all (13 exports, no imports; a
classic relocation binder is documented as not built), so there was nothing to replace.

Probes (x86_64): `x86guest/neg.c` mode `binder` calls the stub through the private libSystem under FEX (the import is a same-length
stand-in renamed by `run.sh`, because ld64 cannot import a name without an underscore from a `.tbd`); `run.sh` pins status 71, the
whole message line on stderr (a one-byte-short write fails) and an empty stdout. `probes.py` mutates the exit status, the length
and the descriptor (stdout instead of stderr); all are caught.
i386: there is no committed or CI-pinned i386 test, because this host has no i386-capable linker (no cctools-port ld64 build).
The stub was run once by hand under FEX: assemble `libsystem_i386.s` (`clang -target i386-apple-macos10.6 -c`), take the bytes of
`dyld_stub_binder` (from its `nm` address to the end of the text) with `otool -t -X`, put them in place of the `hello` code in the
`mkguest.py --format i386` Mach-O (by replacing `i386_code` in a scratch copy of the script), and run
`fex_host --mode i386 IMAGE`: expected status 71 and the message on stderr. It stays unpinned in CI until a host with an i386
toolchain runs the i386guest suite with a `binder` mode like the x86_64 one.
No guest can check argument registers across a lazy call on these arches, since no lazy call can happen.

## Guest dyld, stage 5: dlopen family, image list, thread-local variables (`libsystem/libsystem_dl.c`, `dyld-port/dl*.{sh,c}`, checked 2026-12-13)

Same licence split as stage 3: `libsystem_dl.c` is GPL-3.0-only, holds no APSL text, and was written after reading the APSL-2.0 darling-dyld
sources at the pinned SHA only for the interface facts below. Nothing in `dyld-port/` that enters the dyld binary changed.

- dlopen family (`libsystem_dl.c`). Facts read in `src/dyldAPIs.cpp`: the `dyld_funcs` name table that `_dyld_func_lookup` serves lists
  `__dyld_dlopen_internal(path, mode, callerAddress)`, `__dyld_dlsym_internal(handle, name, callerAddress)` (the caller address is what
  resolves RTLD_NEXT and RTLD_SELF), `__dyld_dlclose(handle)`, `__dyld_dlerror()` and `__dyld_dladdr(addr, info)`. `dlerror` keeps its text in the
  buffer from the helper table's `dlerror_buf` entry (first byte a validity flag), so libSystem only forwards. The `RTLD_*` constants and `Dl_info`
  in our `dlfcn.h` are the host SDK's: a probe program including the SDK `dlfcn.h` printed the `RTLD_*` values and the `Dl_info` field offsets and size, and only those numbers were taken (no comment, wording or other text of the header).
- Image list (`libsystem_dl.c`). From the same name table: `__dyld_image_count()`, `__dyld_get_image_header(index)`, `__dyld_get_image_name(index)`,
  `__dyld_get_image_vmaddr_slide(index)`, and `__dyld_register_func_for_add_image(cb)` / `__dyld_register_func_for_remove_image(cb)` with
  `cb(const struct mach_header *, intptr_t slide)`; each is forwarded unchanged. Our `mach-o/dyld.h` declares only these six, from the public API names.
- Thread-local variables (`libsystem_tlv.c`, `libsystem_tlv.s`). No APSL source was read for this part: neither `threadLocalVariables.c` nor
  `threadLocalHelpers.S` of darling-dyld was opened, and dyld's TLV handling was not consulted beyond the one fact that dyld needs nothing
  of libSystem for it except the add-image callback and the symbol `__tlv_bootstrap`. Format facts come from the public Mach-O file format
  (section types 0x11 `S_THREAD_LOCAL_REGULAR`, 0x12 `S_THREAD_LOCAL_ZEROFILL`, 0x13 `S_THREAD_LOCAL_VARIABLES`, header flag 0x800000
  `MH_HAS_TLV_DESCRIPTORS`) and from reading the sections of guests we linked ourselves (`otool -l` of our own binaries): a descriptor is three
  words {thunk, key, offset}, the thunk is called with the descriptor in x0 and returns the address in x0, and `__thread_data` is followed
  by `__thread_bss`. That the offset is relative to the start of that template, and that the compiler's call preserves every register but
  x0, were established by black-box runs against the host (`tlv.sh`), not by reading Apple code. Our design rewrites each descriptor at
  image load (thunk to our `tlv_get_addr`, key to an image index) and allocates one block per image on first use with `malloc`. That dyld never unloads an image whose header has `MH_HAS_TLV_DESCRIPTORS` was read in darling-dyld `src/ImageLoaderMachO.cpp`, `doRebase` (`setNeverUnload`); known-issues.md relies on it, and `tlv_main` shows a closed TLV library stays usable on both. `_tlv_atexit` is our own list, run first by `exit`; its order against the atexit handlers (newest first, before them) was read off the host by a probe program.

FEX harness, misaligned locked operations: `StrictInProcessSplitLocks` is not set, so a misaligned locked read-modify-write that splits a cache line is emulated with FEX's dual CAS, which is not atomic across threads. The harness runs one guest thread, so nothing observes it.

### M0 deviations from the plan (2026-12-14)

- `bootstrap_port` and `mach_task_self_` are not exported variables (the test launcher runs no initialiser to fill them); guests use
  `task_get_special_port` and `mach_task_self()`.
- The `dyld-port/run.sh` hook that starts a guest through machsrv is not wired: it needs the full dyld build, which was not run.
  T6b proves the same path with the launcher guest.
- The private libSystem's initialiser (`libsystem_init`) now runs the forked mach_msg2 self-test; that path is built but only the
  self-test function itself is exercised here (no dyld run).
- machsrv does not require the `type` key of a lookup (the unchanged hostile probe lacks it); the real launchd does.

## Guest dyld, stage 6: the thread service (`libsystem/libsystem_thread.c`, `dyld-port/{launch.c,threads.sh}`)

Statement for this stage: **the libpthread and xnu pthread sources were not opened** and no debugger or disassembler touched an Apple binary for the code in this
tree. libSystem files stay GPL-3.0-only with no APSL text; `dyld-port/rt/*` (APSL-2.0) is not changed by this stage. Every commit message of the stage carries a
`Sources:` footer that says the same. Each fact below names where it came from.

- Thread start. The launcher calls the public POSIX `pthread_create`, `pthread_join`, `pthread_detach`, `pthread_exit` and `pthread_self` of the host and passes
  the address of the table as `thread_service=HEX` in the apple vector (our own key). That each guest thread is a distinct host thread is shown by our own probe
  `thr_probe.c` and by the mutation `mut_launch` in `threads.sh` (the service runs the function on the calling thread): the probe's join
  then fails. The thread key is each thread's `tpidrro_el0` with the low 3 bits masked off with `~7`, as `dyld-port/rt/rt_sys.c` already does; `libsystem_thread.c` reads it and never writes
  it. The kernel's meaning of those bits is not claimed here (not observed to vary on this host), and no probe pins the mask.
- Locks (`libsystem_lock.c`). Syscall numbers 516 and 544 (the code uses only these two) are `SYS_ulock_*` macros of the public `<sys/syscall.h>` shipped with the toolchain. The operation
  code and the flags are not in any public header; they were found by observation only: `dyld-port/ulock_obs.c` calls the syscalls itself and, by watching them
  block, return and wake, derives wait operation 1 (blocks while the word holds the value, returns at once when it does not, is released by a wake of the same
  code), the flag 0x1000000 (an error comes back as a negative result without the carry flag) and the flag 0x100 (a wake releases every waiter). `lock.sh` re-runs
  the probe and compares its findings with the constants in `libsystem_lock.c`. **An earlier local revision of this stage read the same numbers from the host's own
  library code by disassembly. That was outside the clean-room rules; it was removed before anything was pushed, together with the files that held the result, and
  the numbers were re-derived from the sources above. No value in the tree comes from that dump; the owner and the legal review are told (audit item 5).** The lock
  algorithm (three-state word lock, recursive lock) is the textbook one.
- Condition variables, once, thread-specific keys, mutexes (`libsystem_pthread.c`, `libsystem_thread.c`, `libc/include/pthread.h`). Written from POSIX; the behaviour
  was fixed by running the same test source on the host and on our libSystem and comparing stdout (`pthread_main.c`, `pthread_cond_main.c`, `pthread.sh`), not by
  reading libpthread. `pthread.h` is our own text with our own layouts.
- FILE locks (`libc/glue/glue.c`). The lock word holds an owner number and the waiters flag of musl's `stdio_impl.h` (MIT, vendored); musl's `__lockfile.c` was read for
  that protocol and the code is ours.
- Thread-local storage and errno (`libsystem_tlv.c`, `libsystem_thread.c`). Per-thread blocks and the per-thread errno are our design over the thread table; the
  descriptor layout was already established in stage 5 and is unchanged.
- Mach lookups (`libsystem_bootstrap.c`). The request buffer of `bootstrap_look_up` was one static array; it is now per call (`libsystem_thr_mach.sh`).
- dyld-side facts read in the APSL-2.0 darling-dyld sources at the pinned SHA, for interface facts only: where `dlopen` takes the lock through the helper table and
  drops it before initialisers, that `dlsym` and `dlclose` take none themselves, that the libdyld wrappers (a file this build does not compile) take the lock around
  the other calls, what the dyld-side mutex is used for, and that slots 1 and 2 of the helper table are the acquire and release of the global lock. Nothing was copied.
- Where the interface facts came from, by file: the helper-table lock slots and where `dlopen` takes the lock (`libsystem_dyld.c`, `libsystem_dl.c`) from the darling-dyld files
  named in the dyld-side bullet above and the dlopen/dlclose bullet below; the stdio waiters flag (`libc/glue/glue.c`) from musl's `__lockfile.c`; `libsystem_lock.c` from the
  public syscall macros and `ulock_obs.c`; `libsystem_thread.c` and `libsystem_pthread.c` from POSIX and the host-run tests only. Our own text, with no source beyond the
  above: `libc/shim/pthread_impl.h` (a stand-in for musl's header of the same name, which musl's putc and getc include), the heap lock in `libsystem_malloc.c`, and the
  lock calls in `libc/glue/glue.c`.
- `dyld-port/rt/rt_libc.c` (APSL-2.0 file) is unchanged: its mutex stand-ins are never reached by a guest (`dyld-port/known-issues.md`, stage 6).
- The dlopen/dlclose race (`libsystem_dl.c`). Found by our own logging build of dyld (a throwaway copy with extra output around the lock and the state store,
  not part of this tree) and by reading the APSL-2.0 darling-dyld sources at the pinned SHA only to find where the state word and the lock are used
  (`ImageLoader.h` bitfield, `dyldAPIs.cpp` early release, `ImageLoader.cpp` state store, `dyld2.cpp` garbage collection). The diagnosis and the guard are
  ours; nothing was copied, and no dyld change is in this branch. The give-up of the waits is about 10 s of nanosleeps (100,000 sleeps of 100 us), roughly 4x
  that in wall time on the development host.
- Mutex layout (`libsystem_pthread.c`, `libc/include/pthread.h`). The types are our own layouts, not the platform's; a guest compiled against the SDK header
  and `PTHREAD_MUTEX_INITIALIZER` writes a nonzero signature our lock would read as held; the signature range (above 2, the largest held-lock word) is derived from the public SDK header and
  no other SDK layout is assumed. Lock and trylock return EINVAL on it. Only our own header and `pthread_mutex_init` are supported; recorded in `dyld-port/known-issues.md`, stage 6.

To review (may follow an APSL source closely): none known beyond the disassembly episode above; the ulock operation codes are interface facts about the kernel, now
observed rather than read.

## Mach layer M1 (`machsrv/`, `tests/mldr/macos/probes/mach/e4_regcap.c`, checked 2026-12-14)

Clean-room as in M0: public SDK headers and black-box observation only; no xnu, launchd or libxpc source, no disassembly; the APSL
`dyld-port/rt/rt_mach.c` is never read, linked or copied. "bootstrapd" in FEASIBILITY is an alias of `machsrv` (one server, not two).

| Item | Recalled or observed | Re-confirmed by |
|---|---|---|
| register request: id `0x400000cc`, 2 descriptors, keys handle, flags, name, type, port, domain-port | observed: bytes the public `bootstrap_register` (deprecated, `<servers/bootstrap.h>`) sent to a port we served (`capture.c`) | `probes/mach/run.sh` row E4 against `fixtures/register.hex` |
| check_in request: id `0x400000ce`, 1 descriptor, keys handle, flags, name, type, domain-port | observed: same method, `bootstrap_check_in` | row E4, `fixtures/check_in.hex` |
| `type` value | observed: 7 in register, check_in and lookup alike, so it does not discriminate; the message id does | row E4 compares the three |
| register descriptor order (service port 0, domain port 1) | observed: descriptor 1 is the receiving port, the client's bootstrap port; the other of the two is the service port | row E4 (`domdesc=1`) |
| `bootstrap_register2` | not in the public header; never called | n/a |

No register or check_in reached the real launchd: the client's bootstrap port was ours. Replies to register and check_in are NOT
observed (answering them for real changes launchd state): they are ours, arbitrary and unverified, and a test that passes proves
self-consistency only, never a match with launchd.

Register and check_in handling (`machsrv.c`, `xpc_lookup.c`; unit test `tests/mldr/macos/machsrv_table_unit.c`):
- dispatch is by message id, because the observed `type` is 7 in all three requests; a `type` present and not 7 is refused.
- the service port of a register is taken from descriptor 0 (descriptor 1 is observed to be the domain port, see the table above) and must be a send
  right as received (disposition 17, a port descriptor); anything else is an error reply and the right is destroyed with the message.
- OURS, arbitrary, unverified, with no launchd observation behind them: the register ok-reply (an `error` key of 0), the error codes
  1101 name in use, 1102 unknown or malformed, 1103 already checked in, 1105 table full (numbers from the public `bootstrap.h`, meanings
  ours), and the check_in ok-reply (the lookup reply shape with the port descriptor's disposition set to move-receive, 16). The table cap
  of 64 names is ours. The tests assert these only against the server itself.

`probes/mach/miniserver.c` (the E2 test server named in the probe section above) is retired in M1: nothing builds or runs it. The two
rows it served that no other test covers (fork child reaches the server, host client gets kr 22) now run against the test-only
`machsrv/test/echo_service.c`; its proxy and hostile rows are covered by `machsrv_run.sh` and its wrong-tag row by `libsystem_bootstrap.sh` (probe `strtag`). The file stays in the tree until
its deletion is confirmed.

## Mach layer M2 (`libsystem/`, `dyld-port/rt/rt_mach.c`, `tests/mldr/macos/libsystem_m2*`, checked 2026-12-16)

Licence separation is preserved strictly:
- `src/startup/mldr/macos/libsystem/` (`libsystem_bootstrap.c`, `libsystem_mach.c`, `libsystem_dyld.c`, `libSystem.tbd`) is GPL-3.0-only, contains zero APSL-2.0 source, and shares only `libsystem/mach_msg.h` types. `bootstrap_register` (`0x400000cc`) and `bootstrap_check_in` (`0x400000ce`) share `bs_ask()` using the M1 observed XPC wire contract and `machsrv/xpc_lookup.c`. `mach_task_self_` and `bootstrap_port` are exported in `libSystem.tbd` and initialized in `libsystem_dyld.c:libsystem_init()` (`#ifndef LS_UNIT_TEST`). This resolves the M0 deviation where those two globals were omitted because the earlier launcher ran no initialiser.
- `src/startup/mldr/macos/dyld-port/rt/rt_mach.c` is APSL-2.0 only and includes only `rt.h` (zero GPL includes or GPL code). `mach_msg` and in-place `mach_msg_overwrite` (`!rm || rm == m`) dispatch over trap `-47` (`mach_msg2_trap`), using the public kernel MIG routine `3230` (`mach_port_kobject`) in `dest_class()` to select queue vs kobject class bits, and checking complex-message descriptor count bounds (`ssz >= sizeof(rt_mh_t) + 4`) before reading the body count. Distinct-buffer `mach_msg_overwrite` (`rm && rm != m`) still returns `KR_NOT_SUPPORTED` (`46`).
- Proven locally by `rt_mach_unit`, `seed_service` (22 assertions), real guest `dyld` + `machsrv` startup, and deletion/mutation probes (`tests/mldr/macos/libsystem_m2.sh`), plus `dyld-port` (`hello`, `lazy.sh`, `dl.sh`, `tlv.sh`, `libc.sh`), `libsystem_mach.sh`, `libsystem_machmsg.sh`, `libsystem_bootstrap.sh`, `machlaunch_run.sh`, and `machsrv_m1_run.sh`.

## Mach layer M3 (per-OS `-47` probe and host `mach_msg` fallback, checked 2026-12-17)

- Standalone per-OS probe (`tests/mldr/macos/mach_m3_probe.c`) and expanded `libsystem_mach.c:selftest_child()` verify all assumed trap `-47` (`mach_msg2_trap`) register/option contracts in forked children: `MACH_CLASS_QUEUE` send/receive loopback, `MACH_OPT_RCV_TIMEOUT` (`0x10004003`), `MACH_BITS_COMPLEX` port-descriptor transfer (`x5 = ndesc | rcv_name << 32`), `MACH_CLASS_KOBJECT` MIG `3230` (`mach_port_kobject`), MIG `3409` (`task_get_special_port`), and zero-class negative `SIGKILL`.
- Host fallback ABI (`src/startup/mldr/macos/libsystem/mach_host_ops.h`, GPL-3.0-only) passes a pointer to `{magic=0x444d4f50, version=1, mach_msg_fn, mach_msg_overwrite_fn, task_get_special_port_fn, task_set_special_port_fn}` backed by host `-lSystem` from `dyld-port/launch.c` via `apple[]` (`darling_mach_ops=0x...` and optional `darling_mach_mode=...` from `GUEST_DARLING_MACH_MSG_MODE`). Black-box host probing on 25B78 confirmed host `-lSystem` `mach_msg()` handles message-queue IPC natively while raw kobject MIG sends (e.g. `3409`) over 7-arg `mach_msg()` are killed with `SIGKILL` (`EXC_GUARD`), so `task_get_special_port` / `task_set_special_port` route directly through the host `-lSystem` functions in fallback mode.
- `libsystem/libsystem_mach.c` (`GPL-3.0-only`) selects `auto` (default: run forked `-47` probe, switch to host `mach_msg_fn` / `task_{get,set}_special_port_fn` with stderr diagnostic on mismatch or exit 70 without ops), `raw` (exit 70 on `-47` mismatch), or `fallback` (require valid `darling_mach_ops` or exit 70). State lives in `.bss` so `libSystem.B.dylib` stays at `rebase_size = 0` under `-init_offsets`.
- `dyld-port/rt/rt_mach.c` (`APSL-2.0`) parses `darling_mach_ops` / `darling_mach_mode` with local ABI-matching struct definitions (zero GPL includes) and dispatches `mach_msg` / `mach_msg_overwrite` in `fallback` mode.

## Guest dyld, stage 7 / C2a: private `libc++abi.dylib` and `libunwind` (`src/startup/mldr/macos/libcxxabi/`, `libsystem/`, `dyld-port/cxx*.{h,cpp,sh,txt}`)

No Apple SDK header, xnu source, libpthread source, or disassembly is used. `libc++abi.dylib` compiles pinned LLVM sources (`fetch.sh`, never vendored, Apache-2.0 WITH LLVM-exception; verbatim licence text at `LICENSES/LLVM-Apache-2.0-with-LLVM-exception.txt`) with `-nostdinc -nostdinc++ -O2 -DNDEBUG` against our clean-room headers and private `libSystem.B.dylib`.

| Item | Source | Licence |
|---|---|---|
| 16 `libcxxabi` sources, 8 `libunwind` sources, `libcxx` headers (`cxxrt-sources.sh`) | `darlinghq/darling-libcxxabi` `8c786fcaf0847348bb81ae78cc9aae586a202710`, `darlinghq/darling-libunwind` `dc0d2ed79370de632b6ef56e3719dc2b355dadf8`, `darlinghq/darling-libcxx` `df392543c42c6eb9e149331d1ed4c767f685d14e` | Apache-2.0 WITH LLVM-exception |
| Clean-room C/POSIX headers (`assert.h`, `sched.h`, `inttypes.h`, `time.h`, `pthread.h`, `ETIMEDOUT 60` in `errno.h`, `extern "C"` guards, `mach-o/dyld_priv.h`) | written from ISO C / POSIX and public Mach-O conventions; `mach-o/dyld_priv.h` kept separate from `mach-o/dyld.h` so `libunwind`'s `AddressSpace.hpp` does not collide | GPL-3.0-only |
| `pthread_cond_timedwait` (`libsystem_wait_word_ns`) | `SYS_ulock_wait2` (544) relative-ns timeout verified by an ad-hoc black-box probe on 2026-12-23 (`-60` / `-ETIMEDOUT` with `carry=0`, 20 ms elapsed, mismatch returns 0; uncommitted probe, end-to-end `ETIMEDOUT` covered by `pthread.sh`); overflow-safe unsigned deadline math capped at `9e9` s | GPL-3.0-only |
| Writer-preferring `pthread_rwlock_*` (7 exports) | written from POSIX over `libsystem_lock` / `libsystem_wait_word`; rejects SDK `PTHREAD_RWLOCK_INITIALIZER` signature `0x2DA8B3B4` with `EINVAL` (except `pthread_rwlock_init`, which initializes `*rw`); wakes inside lock before unlock | GPL-3.0-only |
| `_dyld_find_unwind_sections` forwarder (`libsystem_dl.c`) | forwards under recursive `libsystem_dyld_lock` to dyld's `__dyld_find_unwind_sections` entry point | GPL-3.0-only |
| `pthread_mach_thread_np` (`libsystem_thread.c`, `libsystem_pthread.c`) | caches `mach_thread_self()` per live thread slot and deallocates via `mach_port_deallocate` outside `table_lock` | GPL-3.0-only |
| `pthread_qos_max_parallelism`, `_pthread_workloop_destroy`, `pthread_setschedparam` (`libsystem_pthread.c`, `libsystem_mach.c`) | measured on live macOS 26.1 by `libsystem_qos.sh` (host probe vs guest, identical output): BSD syscall 478 `__bsdthread_ctl` cmd `0x800` with the thread-QoS tier (user flags: bit 1 maps to kernel cluster bit 4, dropped when bit 0 is set, and bits above 1 are `EINVAL`, both measured; bit 0 means physical cores per libpthread's documented meaning and is not observable on this host, which has no SMT); BSD syscall 530 `__kqueue_workloop_ctl` cmd 2 with a 32-byte params struct, returns 0 or the errno; MIG `thread_policy` id 3616 to the thread port, request `{NDR, policy, count, base[count], set_limit = 1}` with `set_limit` right after the array, RR base `{prio, opaque word}` (the kernel ignores the quantum), any failure is `EINVAL`; a NULL `param` returns `EINVAL` where live libpthread crashes (deliberate); in fallback mode it goes through the launcher's host `thread_policy_fn`, since host `mach_msg` to a kernel object is killed | GPL-3.0-only |
| `mach_vm_map`, `mach_vm_remap` (`libsystem_mach.c`, `mach_host_ops.h`, `dyld-port/launch.c`) | interface facts from the SDK's generated `mach/mach_vm.h` (`__Request__mach_vm_map_t` / `__Reply__...`, `__Request__mach_vm_remap_t`, 4-byte packed) plus live macOS 26.1 measurements by `libsystem_mach_ext.sh`: MIG ids 4811 and 4813 (subsystem mach_vm 4800), complex requests whose port descriptor (the memory object, or `src_task`) precedes the NDR, both COPY_SEND; map reply `{NDR, RetCode, address}`, remap reply `{NDR, RetCode, target_address, cur, max}`; an invalid object name returns the kernel send error `0x1000000a`, a shared remap of a `vm_allocate` region reports cur 3 / max 7; NULL out-pointers return `KERN_INVALID_ARGUMENT` where the host crashes (deliberate); in fallback mode both go through the launcher's host `mach_vm_map_fn` / `mach_vm_remap_fn`, since host `mach_msg` to a kernel object is killed | GPL-3.0-only |
| `malloc_default_zone`, `malloc_zone_{malloc,calloc,realloc,free,memalign,from_ptr,batch_malloc}`, `malloc_good_size` (`libsystem_malloc.c`), `libc/include/malloc/malloc.h` | clean-room from the public `<malloc/malloc.h>` interface (the zone struct's slot order and offsets, and the entry-point names and signatures) and from probes on live macOS 26.1 run by `libsystem_zone.sh` (host probe vs guest, identical output over the table; the known deviations are in `known-issues.md`): default zone name and version, `from_ptr` NULL for non-heap pointers, memalign rejecting alignments below 8 or not a power of two and `malloc`/`realloc` rejecting sizes of 2^64 - 2^15 and up before the slot runs without touching errno, a NULL memalign result for a zone older than version 5 or without the slot, `good_size` equal to the real block size up to 128 KiB (16-byte steps to 128, quarter octaves above) and the platform's 16 KiB rounding beyond it (our block is 16 bytes smaller there, so only that a request of `good_size` fits is compared). The callers that decided the set are CFBase/CFRuntime/CFString and objc4 (`NSObject`, `Object`, `maptable`, `hashtable2`, `objc-class*`). No Apple libmalloc or Libc source or binary was read | GPL-3.0-only |
| `cxa_demangle_stub.c`, `libcxxabi/{build.sh,hdr_check.sh,README.md}`, `dyld-port/cxx*.{h,cpp,sh,txt}` | clean-room stub (`__cxa_demangle` returns `NULL`, `*status = -1`), zero-SDK build script with anchored `-MD` allowlist and `nm -u` vs `libSystem.tbd` parity check, and host-differential / threaded / mutation test suite | GPL-3.0-only |

Black-box compiler probe confirmed clang arm64 `thread_local` emits `__tlv_atexit` / `__tlv_bootstrap` (no `__cxa_thread_atexit_impl`). `dyld-port/build.sh` shares `cxxrt-sources.sh` with `libcxxabi/build.sh` while keeping dyld's own internal runtime single-threaded.

## Guest dyld, stage 7b / C2b: private `libc++.1.dylib` (`src/startup/mldr/macos/libcxx/`, `libsystem/`, `dyld-port/libcxx*.{c,cpp,sh,txt}`)

No Apple SDK header, xnu source, libpthread source, or disassembly is used. `libc++.1.dylib` compiles 40 pinned LLVM `libcxx` sources (`fetch.sh`, never vendored, Apache-2.0 WITH LLVM-exception; verbatim licence text at `LICENSES/LLVM-Apache-2.0-with-LLVM-exception.txt`) at `-O2` with `-nostdinc -nostdinc++ -fno-aligned-allocation -D_LIBCPP_DARLING_NO_GCC_EMPTY_STRING_CHECK=1`, linking against private `libSystem.B.dylib` and re-exporting `/usr/lib/libc++abi.dylib` via `LC_REEXPORT_DYLIB`.

| Item | Source | Licence |
|---|---|---|
| 40 `libcxx` `.cpp` sources and headers (`libcxx/build.sh`) | `darlinghq/darling-libcxx` `df392543c42c6eb9e149331d1ed4c767f685d14e` (sparse `/include /src`) | Apache-2.0 WITH LLVM-exception (`src/ryu/{d2fixed,d2s,f2s}.cpp` also carry BSL-1.0 notices) |
| Clean-room headers (`uchar.h`, partial ISO C99 `math.h` incl. `nexttoward{,f,l}`, `stdio.h` `remove`, `stdlib.h` `arc4random`, `string.h` `strerror_r`, `time.h` `clock_gettime`/`clockid_t`/`CLOCK_*`, `libcxx/__config_site`) | ISO C99/C11 and POSIX standards; Darwin arm64 ABI constants (`CLOCK_*`, `FP_*`, 128-byte `__mbstate_t` layout/mangling) verified by toolchain assertions; zero Apple header text copied | GPL-3.0-only |
| `clock_gettime` (`libc/glue/glue.c`) | `CLOCK_REALTIME` over `gettimeofday`; `CLOCK_MONOTONIC`/`CLOCK_MONOTONIC_RAW` over arm64 EL0 generic timer (`cntfrq_el0`/`cntvct_el0`; ad-hoc host probe saw `24000000 Hz` across 10 ms `nanosleep`, `libcxx_sys_main.c` asserts `>= 15 ms` across 20 ms `nanosleep`) | GPL-3.0-only |
| `strerror_r` (`libc/glue/strerror.c`) | POSIX XSI `int` return over our existing fixed-width `strerror` table (`0`, `EINVAL` unknown, `ERANGE` with NUL-termination on short buffer) | GPL-3.0-only |
| `arc4random` (`libc/glue/glue.c`) | 32-bit entropy draw over existing `getentropy_` (`SYS_getentropy`) | GPL-3.0-only |
| `libcxx/{build.sh,README.md}`, `dyld-port/libcxx_sys*.{c,sh}`, `dyld-port/libcxx*.{cpp,sh,txt}` | zero-SDK build script with anchored `-MD` allowlist, token-exact `LC_REEXPORT_DYLIB` and `LC_ALL=C comm -23` import checks, host-differential / threaded / mutation test suites | GPL-3.0-only |

## Userland build probe (`tests/mldr/macos/probes/userland/`)

Build-gap probe only: no upstream source is vendored, no `.sdk/` header is read (verified via `-MD` scan, fail-loud exit 3 on leak), and no APSL-2.0 dylib is linked into a GPL-3.0 process.

| Item | Source | Licence |
|---|---|---|
| `fetch.sh`, `probe.py`, `run.sh`, `README.md` | written for this fork to measure `-O2` `-nostdinc -nostdinc++` compile readiness against private `libSystem.B.dylib`, `libc++abi.dylib`, and `libc++.1.dylib` (1100 unique exported symbols) | GPL-3.0-only |
| `libdispatch` (probed, never vendored; baseline before clean-room headers) | `darlinghq/darling-libdispatch` `820e37e0e7937d8649e384bf5804f34365ae3646` (31 sources + 2 skipped MIG-generated `protocol{Server,User}.c`: 2 ok defining 0 symbols, 29 fail at `Availability.h`, 130 static missing includes, 0 `.sdk/` leaks) | Apache-2.0 (`LICENSE`; GPL-3.0 compatible; 2026-12-24 owner decision: clean-room minimal headers) |
| `objc4` (probed, never vendored; baseline before clean-room headers) | `darlinghq/darling-objc4` `11996c1189794c94a49f8ecb96adcc18ade75ee3` (38 sources: 6 ok of which 5 define 0 symbols under `#if !__OBJC2__`, 32 fail incl. 28 at `TargetConditionals.h`, 2 intra-`objc4` undefined syms `_objc_release`/`_objc_retain` from `NSObject.mm`, 61 static missing includes, 0 `.sdk/` leaks) | APSL-2.0 (`APPLE_LICENSE`; owner/legal gate for linking into GPL-3.0 process) |
| `corefoundation` (probed, never vendored; baseline before clean-room headers) | `darlinghq/darling-corefoundation` `835e4019d27273fb5787a937e56365ee606fdd25` (139 sources + unprobed `${cf_urlcomponents_sources}`: 0 ok, 139 fail at `CoreFoundation/CFBase.h`, 78 dangling symlinks: 40 direct under `include/CoreFoundation/` into uninitialized nested `swift-corelibs-foundation` and 38 indirect at repo root, 190 static missing includes, 0 `.sdk/` leaks) | Mixed: APSL-2.0 (`APPLE_LICENSE`, 75 probed files), MPL-2.0 (`LICENSE`, 1 explicit + 44 Apportable + 8 headerless), Apache-2.0 with Runtime Library Exception (`THIRD-PARTY-NOTICES.md`), and 11 `GPL-3.0-or-later` files (owner/legal gate parallel to `darling-dyld`; `probe.py` reports `APSL-2.0` via `APPLE_LICENSE` precedence) |

## Clean-room minimal Darwin/POSIX/BSD/Mach headers (`libsystem/libc/include/`)

Per 2026-12-24 owner decision (clean-room minimal headers, zero Apple SDK headers), added 57 clean-room headers under `src/startup/mldr/macos/libsystem/libc/include/`, `_LS_*_DEFINED` typedef guards across `pthread.h`, `time.h`, `unistd.h`, and `stdio.h` (plus `unsigned long clock_t` in `time.h` and `__unused -> __pad` in `pthread.h` only). Zero Apple SDK header text copied; verified via `-MD` allowlist in `libcxxabi/hdr_check.sh`, `libcxxabi/build.sh` (25 objects, 30 imports, 405 exports), `libcxx/build.sh` (40 objects, 105 imports, 436 exports), `tests/mldr/macos/probes/userland/run.sh` (0 `.sdk/` leaks), and external `pr/42-macos-licence-hygiene`'s `check_licence_hygiene.sh --tree`.

| Group | Files | Source | Licence |
|---|---|---|---|
| Availability & target (`1a`, `1b`) | `Availability.h`, `AvailabilityMacros.h`, `TargetConditionals.h`, `sys/cdefs.h`, `os/availability.h` | public Darwin version numbering, BSD `cdefs` conventions, compiler predefined target macros | GPL-3.0-only |
| `os/` & QoS (`1c`) | `os/{base,overflow,assumes}.h`, `sys/qos.h`, `pthread/qos.h` | public compiler overflow/assume builtins and Darwin QoS class values | GPL-3.0-only |
| POSIX/BSD (`2a`, `2b`) | `sys/{types,time,stat,mman,signal,errno,queue,uio,socket,param,sysctl,mount}.h`, `signal.h`, `semaphore.h`, `netinet/in.h`, `machine/endian.h`, `search.h`, `syslog.h`, `Block.h`, `firehose/tracepoint_private.h` | POSIX, BSD queue contracts, public Darwin LP64 ABI (`4`-byte `suseconds_t`/`useconds_t`, `144`-byte `stat`, `104`-byte `siginfo_t`, `HW_MEMSIZE`/`HW_AVAILCPU`), public Clang Blocks ABI, minimal firehose probe typedefs | GPL-3.0-only |
| Mach (`3a`, `3b`, `3c`) | `mach/{boolean,kern_return,std_types,port,clock_types,mach_types,mach_time,mach_traps,mach_error,message,mach_port,host_info,mach_host,clock,mig_errors,notify,mach_interface,mach,mach_vm,vm_map,exception,host_special_ports}.h` | public XNU LP64 Mach ABI (`#pragma pack(push, 4)` on OOL descriptors, trailers, `host_basic_info`; `44`-byte notifications; `KERN_INVALID_OBJECT=29`; `TIME_ABSOLUTE=0`/`TIME_RELATIVE=1`) and `libsystem_mach.c` | GPL-3.0-only |
| `malloc/`, `libkern/`, `event` (`3c`) | `malloc/malloc.h`, `libkern/{OSAtomic,OSByteOrder,OSCrossEndian}.h`, `sys/event.h` | public zone malloc API, compiler atomic/bswap builtins, public kqueue LP64 ABI (`#pragma pack(push, 4)` on `struct kevent`) | GPL-3.0-only |

Updated `userland_probe` results (0 `.sdk/` leaks): `libdispatch` static missing `130 -> 75` (`posix_c` `16 -> 3`, `darwin_private` `64 -> 24`; 27 C/C++ files advance to `pthread/workqueue_private.h`, 2 `.m` files stop on `objc/NSObject.h`); `objc4` `61 -> 46` (`posix_c` `5 -> 0`; cleared all 28 `TargetConditionals.h` stops); `corefoundation` `190 -> 167` (`posix_c` `20 -> 11`, `darwin_private` `37 -> 23`).

## `libdispatch` clean-room compile probe (`src/startup/mldr/macos/libdispatch/`)

Compile-only measurement of Apache-2.0 `darling-libdispatch` (`820e37e0e7937d8649e384bf5804f34365ae3646`, never vendored, zero upstream patches) at Release `-O2` with `-nostdinc -nostdinc++` and zero `.sdk/` leaks (no dylib linked, no APSL-2.0 binary touched).

| Item | Source | Licence |
|---|---|---|
| `config/config_ac.h`, `dispatch/private.h`, `objc/objc.h`, `os/atomic_private.h`, `compile_probe.sh`, `README.md` | clean-room autoconf/compile-probe headers (C11 `<stdatomic.h>`, public XNU arm64 `_COMM_PAGE_START_ADDRESS=0x0000000fffffc000ULL`, `_COMM_PAGE_CPU_QUIESCENT_COUNTER=+0x180ULL` compile-time only) | GPL-3.0-only |
| Supporting clean-room headers (`pthread/qos_private.h`, `sys/work_interval.h`, `os/lock.h`, `mach/vm_param.h`) and small additions in `errno.h` (`ECANCELED`), `libkern/OSByteOrder.h` (`OS*ByteOrder`), `mach/mach.h`, `mach/mach_time.h` (`mach_get_times`), `mach/mach_traps.h` (`thread_switch`/`SWITCH_OPTION_*`), `mach/mach_types.h` (`mach_voucher_t`/`MACH_VOUCHER_NULL`), `mach/message.h` (`mach_msg_filter_id`), `malloc/malloc.h` (`memory_reader_t`), `pthread.h` (`<sched.h>`), `sched.h` (`struct sched_param`), `sys/event.h` (`EV_UDATA_SPECIFIC`/`EVFILT_SYSCOUNT`), `sys/mount.h` (`<sys/param.h>`), `time.h` (`clock_gettime_nsec_np`) | public POSIX, C11, and Darwin LP64 ABI specifications; zero Apple SDK text copied | GPL-3.0-only |

Results (`compile_probe.sh`, Release `-O2`, 0 `.sdk/` leaks, mutation removing `config/config_ac.h` fails `0/20`): **11/20 core sources compiled cleanly** (`apply.c`, `benchmark.c`, `event/event.c`, `event/workqueue.c`, `once.c`, `semaphore.c`, `shims.c`, `shims/yield.c`, `source.c`, `time.c`, `transform.c`; `97` defined symbols, `94` missing vs `1100` exports of which only **12** are external: 4 Blocks runtime, `___udivti3`, and 7 `libSystem`/Mach/pthread calls). `userland_probe` also improved: `libdispatch` `75 -> 72`, `objc4` `46 -> 45` (`first_miss_hdrs` `4 -> 3`, clearing `mach/vm_param.h`).

Follow-up (`libdispatch-core2`, `USE_MACH_SEM=1`, `USE_POSIX_SEM=0`): added clean-room `sys/ulock.h`, `mach/sync_policy.h`, `mach/semaphore.h`, and incremental Darwin/POSIX constants/prototypes in `mach/{mach,mach_vm,mach_traps}.h`, `fcntl.h`, `sys/{types,queue}.h`, `stdlib.h`, `unistd.h`, `errno.h` (`EWOULDBLOCK`, `ENOTSUP=45`). **14/20 core sources compiled cleanly** (adds `src/allocator.c`, `src/io.c`, `src/shims/lock.c`; `148` defined symbols, `177` undefined total, `107` missing vs `1100` exports of which **24** are external: 4 Blocks runtime, `___udivti3`, and 19 `libSystem`/Mach/ulock/pthread calls; `userland_probe` `libdispatch` `static_miss_hdrs` `72 -> 71`, `darwin_private` `22 -> 21`, `sdk_leaks=0`).

Follow-up (`libdispatch-mig`, build-time `migcom` over clean-room `mig_defs/mach/{std_types,mach_types}.defs`): generates `protocol.{h,User.c}` and `protocolServer.{h,c}` from upstream `src/protocol.defs` with `-nostdinc` and anchored `-MD` leak checks; adds clean-room `mach/{ndr,mig}.h`, moves `NDR_record_t` out of `mach/mig_errors.h` into `mach/ndr.h`, and adds `msgh_reserved` + `mach_msg_type_descriptor_t` in `mach/message.h`. **14/20 core sources + 2/2 generated MIG stubs = 16 objects** (`159` defined, `189` undefined total, `117` missing vs `1100` exports of which **26** are external, adding `_NDR_record` and `_mach_msg_destroy`); `event_kevent.c`, `init.c`, and `queue.c` all clear `protocol*.h` and now stop on `NOTE_NSECONDS`, ObjC vtable `_os_obj_xref_dispose`, and `TAILQ_CONCAT` respectively.

Follow-up (`libdispatch-queue`, unlocks `src/queue.c`): adds clean-room `mach/policy.h` (`POLICY_{NULL,TIMESHARE,RR,FIFO}`), `TAILQ_CONCAT` in `sys/queue.h`, POSIX/Darwin pthread prototypes in `pthread.h` and `pthread/qos_private.h` (`_pthread_workloop_destroy`), `rand` in `stdlib.h`, `sigsuspend` in `signal.h`, and `sleep` in `unistd.h`. **15/20 core sources + 2/2 generated MIG stubs = 17 objects** (`280` defined, `259` undefined total, `149` missing vs `1100` exports: `108` intra-`libdispatch` incl. 12 `__OS_dispatch_*_vtable` + **41** external: 4 Blocks runtime, `___udivti3`, 4 workgroup/voucher SPI, and 32 `libSystem`/Mach/ulock/pthread/POSIX calls; `0` `.sdk/` leaks).

Follow-up (`libdispatch-kevent`, unlocks `src/event/event_kevent.c`): adds clean-room `mach/error.h` (`err_{system,sub,get_system,get_sub}`, `err_mach_ipc`, included by `mach/mach_error.h`) and `sys/guarded.h` (`guardid_t`, `GUARD_{CLOSE,DUP,SOCKET_IPC,FILEPORT}`, `guarded_{open,kqueue,close}_np`, enabling `HAVE_SYS_GUARDED_H=1` in `config/config_ac.h`), plus incremental Darwin/BSD/Mach definitions in `errno.h` (`EINPROGRESS=36`), `sys/queue.h` (`LIST_FOREACH_SAFE`), `sys/param.h` (`powerof2`), `sys/event.h` (`NOTE_{NSECONDS,ABSOLUTE,LEEWAY,CRITICAL,BACKGROUND,MACH_CONTINUOUS_TIME,MACHTIME,TRIGGER,EXITSTATUS}`, `EV_SET_QOS`, `KEVENT_FLAG_WORKQ`, 72-byte `struct kevent_qos_s`, `kqueue_id_t`, `kevent_{qos,id}`), `mach/port.h` (`MACH_PORT_INDEX`), `mach/message.h` (52-byte `mach_msg_audit_trailer_t`, `round_msg`, `MACH_MSG_TRAILER_FORMAT_0`, `mach_msg_options_t`), `mach/notify.h` (`MACH_NOTIFY_LAST`), `mach/host_special_ports.h` (`HOST_LOCAL_NODE`, `host_get_host_port`), `mach/mach_host.h` (`HOST_NOTIFY_CALENDAR_CHANGE`, `HOST_CALENDAR_CHANGED_REPLYID`, `host_get_special_port`, `host_request_notification`), `os/base.h` (`os_unlikely`), and `stdlib.h` (`alloca`). **16/20 core sources + 2/2 generated MIG stubs = 18 objects** (`318` defined, `280` undefined total, `145` missing vs `1100` exports: `96` intra-`libdispatch` incl. 12 `__OS_dispatch_*_vtable` + **49** external: 4 Blocks runtime, `___udivti3`, 5 workgroup/voucher SPI incl. 3 `_voucher_*` from `src/voucher.c`, and 39 `libSystem`/Mach/ulock/pthread/POSIX calls adding `_guarded_{close,kqueue,open}_np`, `_host_{get_special_port,request_notification}`, `_kevent_qos`, `_mach_port_request_notification`; `0` `.sdk/` leaks, mutation `0/20`). `userland_probe` (`sdk_leaks=0`): `libdispatch` `static_miss_hdrs=70` (`darwin_private=20`), `objc4` `44`, `corefoundation` `166`.

## Host seams and ARCH_LINT (`src/startup/mldr/macos/host/`, `tests/mldr/macos/arch_lint.*`)

Darling-authored, GPL-3.0-only. The x86_64 values come from our own probe `probes-arch/x86host_facts.c` run under Rosetta 2 on macOS 26.1 (page 4096, timebase 1/1, `gs` TSD, `syscall` with `0x2000000|n` BSD and `0x1000000|n` Mach classes, `r10` for argument 4, low 4 GiB with `-pagezero_size 0x1000`) and from the public Mach-O and syscall interfaces. No Apple source or binary was consulted.
## Mach layer M4 (multi-child `machsrv`, `posix_spawn` inheritance, sibling rendezvous, checked 2026-12-24)

Clean-room GPL-3.0-only work; zero APSL-2.0 source touched, zero Apple private SDK headers, zero disassembly.

- `machsrv/machsrv.{h,c}` adds `MACHSRV_MAX_CHILDREN = 16` and `machsrv_serve_many()` (50 ms `machsrv_step()` poll plus `waitpid(WNOHANG)` across all children, rejecting `pids[i] <= 0`, optional `on_reap(idx)` hook invoked after `waitid(P_PID, ..., WEXITED | WNOHANG | WNOWAIT)` while `SIGTERM`/`SIGINT` are blocked so child slots clear before reaping, with `machsrv_serve()` delegating to it). `machsrv/machsrv_main.c` adds repeatable `--also CMD [ARGS...]`, rejects empty/`""` commands and `> 16` commands, forwards `SIGTERM`/`SIGINT` to published nonzero slots, uses `__ATOMIC_SEQ_CST` for the spawn-loop `caught_sig`/`nchildren` handshake, clears `children[k]` via `on_reap` before reaping to avoid recycled-PID signals, and drains already-spawned children through `machsrv_serve_many()` on partial spawn failure. `machsrv/build.sh` compiles with `-O2 -Wall -Werror`.
- Empirical observation on macOS 26.1 (`25B78`) arm64 (`tests/mldr/macos/mach_m4_unit.c`, `tests/mldr/macos/mach_m4_spawn.c`, `tests/mldr/macos/mach_m4_guest.c`, `tests/mldr/macos/mach_m4.sh`):
  - Default `posix_spawn(..., NULL, NULL, ...)` (NULL attr) inherits a parent's replaced `TASK_BOOTSTRAP_PORT` across `exec` into `launch` + guest `dyld` + private `libSystem`, matching explicit `posix_spawnattr_setspecialport_np(..., TASK_BOOTSTRAP_PORT)` and `fork` + `execv` (3/3 clients reached the sibling server, denied host service lookup returned `0x44e`).
  - Explicit `posix_spawnattr_setspecialport_np` with a dummy receive/send port (run while the sibling server is still alive and registered in `machsrv`) isolates the child (nonzero `bootstrap_port`, both lookups time out with `0x10004003`).
  - Direct sibling client/server rendezvous under `machsrv --run ... --also ...` passes in both `raw` (`-47`) and `fallback` (`darling_mach_ops`) modes; `SIGTERM` exits `143` and `SIGINT` exits `130` with both sleep children terminated; partial spawn failure exits `3` with the first child reaped; early-exit child reap followed by `SIGTERM` exits `143` and kills the surviving sibling.
  - Mutation probes in `mach_m4.sh` catch `no_specialport` (lookup-only `isolated` mode so no `bootstrap_register` reaches host `launchd`), `no_also_spawn` (`ncmds = 1`, exit `20` with `lookup_kr=0x44e`), `serve_only_first`, and `sigterm_first_only`.
- Environment note (macOS SIP): `/bin/bash` exec strips `DYLD_*` variables (including `DYLD_OUT`), so `tests/mldr/macos/mach_m4.sh` relies on the default `$REPO/build-macos/dyld/out/dyld` path (build or seed it inside the worktree rather than exporting `DYLD_OUT`).

## Mach layer M5 (PPC Mach translation and echo-service round trip, checked 2026-12-24)

Clean-room GPL-3.0-only work; zero APSL-2.0 source touched, zero private SDK headers, zero disassembly.

- `src/startup/mldr/macos/ppc_mach.{h,c}` translates 32-bit big-endian PPC Mach traps and messages to host arm64 `-lSystem` APIs and 4K `gmem` mappings:
  - Header (`mach_msg_header_t`, 24 bytes) and port-descriptor (`mach_msg_port_descriptor_t`, 12 bytes) endian translation with OOL/OOL-ports rejection and bounds checks (`PPC_MACH_MSG_MAX = 8192`, `PPC_MACH_MAX_DESC = 16`).
  - `ppc_mach_ndr_swap_u32()` swaps 32-bit words following an 8-byte `NDR_record_t` using `offsetof(NDR_record_t, int_rep) == 4` (`0` = BE, `1` = LE).
  - 9 Mach traps: `vm_allocate` (`-10`, 4K `gmem` anywhere/fixed), `vm_deallocate` (`-12`), `mach_port_allocate` (`-16`), `mach_port_deallocate` (`-18`), `mach_port_mod_refs` (`-19`), `mach_port_insert_right` (`-21`), `mach_reply_port` (`-26`), `mach_task_self` (`-28`), and `mach_msg` (`-31`).
  - Kobject MIG calls targeting `mach_task_self()` are intercepted in `handle_task_mig()` (`3409` `task_get_special_port`, and `-303` `MIG_BAD_ID` reply for unknown IDs when receiving with `rcv_size >= 36` and a matching nonzero reply port, else `KERN_NOT_SUPPORTED`) to avoid macOS 26.1 `EXC_GUARD` `SIGKILL` on 7-arg host `mach_msg()`.
- `tests/mldr/macos/ppcguest/ppcg_host.c` dispatches negative trap numbers (other than `TRAP_swtch_pri` `-59`) through `ppc_mach_trap()` without touching `CR0.SO` or `pc`; `tests/mldr/macos/ppcguest/libsystem_ppc.s` exports the 9 `MTRAP` stubs (`45` sorted exports total); `tests/mldr/macos/ppcguest/neg.c` and `ppcguest/run.sh` update the unhandled `machtrap` negative to `-99` (`4294967197`).
- Proven locally on macOS 26.1 (`25B78`) arm64 by `tests/mldr/macos/ppc_mach_unit.c` (`-O2 -Wall -Wextra -Werror -Wcast-align -Wstrict-aliasing=2`, fixed `0x10000000000ULL` `gmem` base), `tests/mldr/macos/mach_m5.sh` (PPC guest `mach_m5_guest.c` at `-O2` against `echo_service` at `-O2` and `ppcg_host` built `Release` across `interpreter`/`cached`/`jit` cores plus 5 mutation probes: `no_hdr_swap`, `no_desc_swap`, `no_ndr_swap`, `vm_alloc_no_be`, `port_alloc_no_be`), `src/startup/mldr/emu/ppc/macos/run.sh`, and `tests/mldr/macos/ppcguest/run.sh` (`45` exports, 248-line identical BSD differential output, `ppcguest OK`).

## Mach layer M6 (guest-side vchroot path remapping, checked 2026-12-24)

Clean-room GPL-3.0-only work; zero APSL-2.0 source touched, zero private SDK headers, zero disassembly.

- `src/startup/mldr/macos/libsystem/libsystem_vchroot.{h,c}` remaps guest paths inside private `libSystem.B.dylib` using `.bss`-only state so the dylib keeps `rebase_size = 0` and zero fixups. It performs iterative component-by-component symlink resolution with root-clamped `..`, `lstat`-based directory checks for `..` and `openat` `dirfd`, `EBADF` for invalid negative `dirfd`, `ELOOP` beyond depth `32`, trailing-slash preservation (`want_dir`), safe `/dev/{null,zero,urandom,random,tty}` pass-through when normalized and absent in root (disabled for `unlink` and `chdir`), `unexpand`/`strip` with a `/` boundary, and errno-preserving `__libsystem_vchroot_open_raw` returning `-errno` for musl `SYS_open`.
- `src/startup/mldr/macos/dyld-port/launch.c` adds `--vchroot` (requires `--root`, rejects duplicate `--root` and `GUEST_DARLING_VCHROOT=`, strips host `DARLING_VCHROOT=`, passes `darling_vchroot=<root>` in `apple[]`, and `chdir`s into `--root` if host cwd lies outside it). `libsystem.s` routes the 8 interposed stubs (`open`, `openat`, `unlink`, `chdir`, `access`, `fcntl`, `stat`, `lstat`) through hidden `_vraw_*` symbols via `.set VRAW` / `.if VRAW` while preserving `STUB`/`STUBV` lines verbatim for `libsystem_bsd.sh`, adds `_vraw_readlink` (BSD `58`), and strips `_getcwd` output at label `1:`. `libc/shim/syscall_arch.h` hooks `n == 5` in `__syscall3` to `__libsystem_vchroot_open_raw`, and `libc/glue/glue.c` unexpands `_NSGetExecutablePath` when active.
- Proven locally on macOS 26.1 (`25B78`) arm64 by `tests/mldr/macos/vchroot_unit.c` (`-O2 -Wall -Wextra -Werror -DVCHROOT_HOST_UNIT`), `tests/mldr/macos/mach_m6.sh` (`24` vchroot checks, `4` inactive checks, CLI negatives, and `5` mutation probes: `no_vchroot_init`, `no_dotdot_clamp`, `no_symlink_follow`, `no_unexpand`, `no_eloop`), and `tests/mldr/macos/libsystem_run.sh`.

## fwbuild (`fwbuild/`)

| Item | Source | Licence |
|---|---|---|
| `fwbuild/` | written for this fork | GPL-3.0-only |

## os_unfair_lock, TSD and key headers (`libsystem/libc/include/{os/lock_private.h,pthread/tsd_private.h}`, `libsystem/libsystem_oslock.c`)

Written clean-room from public knowledge of the names and numbers only: `os_unfair_lock` and `os_unfair_recursive_lock` function names and the
public `os/lock.h` ABI (one 32-bit word), the private `_with_options_inline`/`_unlock_inline`/`tryunlock4objc` names objc4 calls, and Apple's
framework thread-specific key numbers (objc 40-49, CoreFoundation 50-59) and the public option values `OS_UNFAIR_LOCK_DATA_SYNCHRONIZATION` 0x10000 and
`OS_UNFAIR_LOCK_ADAPTIVE_SPIN` 0x40000. No Apple header, libplatform or libpthread source was opened for
them; the lock word layout (owner thread id, bit 31 for sleepers) and the recursive depth count are our own. `_pthread_{get,set}specific_direct`
are plain calls to `pthread_{get,set}specific` and `_pthread_has_direct_tsd()` is 0: no kernel-set TSD slot is read. Behaviour is pinned by
`tests/mldr/macos/libsystem_oslock.sh` (public lock lines compared with the host libSystem, abort-on-misuse, key table mutations).

## libSystem additions for objc4 and CoreFoundation (`libsystem/libsystem_objcsup.c`, `libsystem_mach.c`, `libsystem.s`, `libc/glue/glue.c`)

Written from public names and documented behaviour; no Apple source. MIG message ids 3402 (`task_threads`), 3603 (`thread_get_state`), 3226 and
3227 (`mach_port_insert_member`, `extract_member`) are the public subsystem numbers (3400, 3600, 3200 series) and are confirmed by the host-vs-guest
differential in `libsystem_objcsup.sh`, as are the `mk_timer` trap numbers -91 to -94 and the ARM_THREAD_STATE64 word layout (68 words: x0-x28, fp, lr, sp,
pc, cpsr). The Mach-O walk uses the documented `mach_header_64`, `segment_command_64` and `section_64` field layouts; its edge cases (a NULL pointer
with the size for `__PAGEZERO`, size zeroed for a missing `getsectdatafromheader_64` section) were read off the host libSystem by black-box runs.
`ftruncate` and `issetugid` are the x86_64 libSystem's wrappers (`libsystem_x86_64.s` on `macos/x86_64-libc`, 6793113ae8): the same BSD numbers.
`abort_with_reason`, `_simple_asl_log`, `os_feature_enabled_simple` and `os_variant_has_internal_diagnostics` are documented stubs (stderr, false).

## The dyld calls objc4 makes (`libsystem/libsystem_dyld_objc.c`, `libc/include/mach-o/dyld_priv.h`, `libc/include/crt_externs.h`)

Names and signatures are those of the public and SPI headers as Apple's objc4 (Darling's pin 1715c38c) calls them; the forwarders reach the entries our
dyld already publishes (`__dyld_objc_notify_register`, `__dyld_get_dlopen_image_header`, `__dyld_get_image_slide`, `__dyld_get_image_header_containing_address`,
`__dyld_image_path_containing_address`, `__dyld_is_memory_immutable`, `__dyld_get_shared_cache_range`, `__dyld_shared_cache_some_image_overridden`,
`__dyld_get_prog_image_header`), whose names were read in the APSL-2.0 darling-dyld `src/dyldAPIs.cpp` name table; no text of it is copied. The
notifier's order (mapped for every loaded image with an `__objc_imageinfo` section, init before an image's initialisers, unmapped when it is closed) and
the second-registration behaviour are what `libsystem_dyld_objc.sh` observes in our dyld2. `dyld_program_sdk_at_least` reads `LC_BUILD_VERSION` and
`LC_VERSION_MIN_MACOSX` of the program's header by their documented layouts; the macOS versions of `dyld_fall_2018_os_versions` and
`dyld_fall_2020_os_versions` are the ones the SPI header comments give. The host comparison in the test is black-box.

## libm of the private libSystem (`libsystem/libc/musl-files-arm64.txt`, `libc/glue/math.c`)

The double-precision libm (acos asin atan atan2 sin cos tan exp exp2 log log10 pow fmod modf sqrt floor, expf, tanhf and their reduction and table files) is musl v1.2.5 (MIT), built from the tree `libc/fetch.sh` pins, with musl's aarch64 `sqrt.c` and `floor.c`. `__sincos_stret` is our own text, written from its public contract (returns {sin, cos} in d0 and d1). `__exp10` is `pow(10, x)`: musl's `exp10` is up to 3.6 ULP off the true value, and `pow` makes every 10^n from 1e-20 to 1e22 exact (tested). `libsystem_libm.sh` compares 11917 rows (a value table of signed zeros, infinities, NaN, subnormals, arguments near 2^337, pow special cases, and 200 pseudo-random arguments) with the host libSystem: infinities, zeros and NaN must match exactly, finite values within 0 ULP (fmod, modf), 3 (tan) or 2 (the rest). Measured worst on the table: 1 ULP, on every function that is not bit-exact; a full-domain sweep reaches tanhf 2 ULP and tan 3 ULP, exactly the stated bounds. The Apple x86_64 libm under Rosetta differs from the arm64 one by up to 3 ULP (tan).

## opendir, readdir, closedir, readlink, setlocale, sscanf, time, memset_pattern16 (`libsystem/libc/`)

`opendir`, `readdir` and `closedir` are `glue/dirent.c` of the x86_64/i386 libSystem, verbatim (macos/x86_64-libc, 6793113ae8; `rewinddir` and `dirfd` come with it and stay unexported), over getdirentries64
(BSD syscall 344); `readlink` is the BSD syscall 58. `sscanf` is musl's (`vfscanf.c`, `vsscanf.c`, `sscanf.c`, `mbsinit.c`, MIT). `time` (gettimeofday), `setlocale`
("C" and "POSIX" only) and `memset_pattern16` (the documented 16-byte repeat) are our own text in `glue/misc.c`. `libsystem_libcfn.sh` compares all of them with the host libSystem.

## libobjc.A.dylib (`libobjc/`, `tests/mldr/macos/libobjc_{run.sh,run.m,layout.c,bench.m,more.m,noload.m,dlerr.c}`)

The runtime is Apple's objc4 as Darling carries it: `darlinghq/darling-objc4` `1715c38c0cabf74d5931fe1d8434974afc1be0d0` (APSL-2.0), fetched by `libobjc/fetch.sh` into the build directory and never vendored. It is built under `-nostdinc` against our own libc headers, so no header comes from an Apple SDK (`build.sh` checks every `-MD` file). Headers that are not ours are wrapped by `build.sh` as one-line `#include "<absolute path>"` files over checkouts that `dyld-port/fetch.sh` pins, read only and not copied; they are APSL-2.0 (xnu, cctools, libplatform, dyld; `nlist.h` also carries the BSD text of the University of California) or Apache-2.0 WITH LLVM-exception (libunwind), except `Block_private.h`, which is marked only with Apple's LLVM licence tag (`@APPLE_LLVM_LICENSE_HEADER@`). Each wrapped header, with the check that it matches our libSystem (`libobjc_layout.c` compares sizes with the host SDK, and the Block flags with libdispatch's own runtime):

| Wrapped header | From | What libobjc takes from it | Match to our libSystem |
|---|---|---|---|
| `mach-o/{loader,fat,nlist}.h`, `arm/arch.h`, `architecture/byte_order.h` | xnu `EXTERNAL_HEADERS`, `osfmk/arm`, `EXTERNAL_HEADERS/architecture` | Mach-O structures and constants | sizes of `mach_header_64`, `segment_command_64`, `section_64`, `dylib_command`, `nlist_64`, `fat_arch` equal the host SDK's |
| `mach-o/{getsect,ldsyms}.h` | cctools `include` | declarations of `getsectiondata`, `getsegmentdata`, `getsectdatafromheader_64`, `_mh_dylib_header` | libSystem exports the three functions; `_mh_dylib_header` is linker-made |
| `mach/machine.h` | xnu `osfmk/mach` | `cpu_type_t`, `CPU_TYPE_*` | `cpu_type_t` is `integer_t`, 4 bytes; our `mach/machine/vm_types.h` supplies what it includes |
| `sys/reason.h`, `os/reason_private.h` | xnu `bsd`, `libkern/os` | `OS_REASON_*` for `abort_with_reason` | constants only |
| `libkern/OSCacheControl.h`, `_simple.h` | libplatform | `sys_icache_invalidate`, `_simple_asl_log` declarations | both functions exist in libSystem (`_simple_asl_log` writes to stderr) |
| `objc-shared-cache.h` | dyld `include` | `objc_opt::` types; `VERSION` is 15, so `patches/0002` sets the table version to 15 | no shared cache: the table is empty, and the dyld calls answer "none" |
| `Block_private.h` | xnu `libkern` | block layout accessors | flags and `Block_layout` size checked against libdispatch's `BlocksRuntime/Block_private.h` |
| `libunwind.h`, `__libunwind_config.h` | darling-libunwind | `unw_*` for objc-exception.mm's backtrace code | `unw_proc_info_t` and `UNW_REG_*` equal the host SDK's; `unw_context_t` and `unw_cursor_t` do not (the host's libunwind is newer: 1336 and 1632 bytes), and are right by construction, since our libc++abi is built from this same header |
| `objc/*.h` | the fetched objc4 `runtime/` | its own public headers | itself |

Written here (GPL-3.0-only, from public names and numbers; `libobjc/include/`): `os/feature_private.h` (the macro calls the plain exported function with stringified arguments), `System/pthread_machdep.h`, `CrashReporterClient.h`, `os/linker_set.h`, `os/variant_private.h`, `execinfo.h`, `mach/{vm_prot,vm_types,vm_param,shared_region,mach}.h` and `mach/machine/{vm_types,thread_status}.h`, `mach-o/dyld_priv.h` (the SDK-version constants), `Block.h`, `pthread.h`, `string.h`, `stdlib.h`, `unistd.h`, `sys/stat.h` (each one adds names to our libc header with `#include_next`), `selfstart.c`.

Patches to the fetched source (`libobjc/patches/`, applied to a copy):
1. `objc_thread_self()` returns `pthread_self()`: Apple reads a kernel-set TSD slot that our libSystem does not have, and `pthread_getspecific(0)` is not a thread identity.
2. `objc-sel-table.S` writes preopt table version 15 instead of 16, the version of the `objc-shared-cache.h` in our pinned dyld; the runtime refuses a table whose version differs.

`libobjc` starts the runtime in two ways: libSystem's initializer calls `_objc_init` last (found with `dlsym(RTLD_DEFAULT)`), and `selfstart.c` does the same from libobjc's own constructor for a libobjc that arrives by `dlopen`. `selfstart.c` also registers the retain, release and destruct callbacks with the Block runtime (`_Block_use_RR2`), as libdispatch's `_os_object_init` does on macOS; ours is built without Objective-C.

`libobjc-trampolines.dylib` (`/usr/lib`, installed beside libobjc) is built by `libobjc/build.sh` from the fetched `objc-blocktramps-arm64.S` alone, as `runtime/CMakeLists.txt` does (install name `/usr/lib/libobjc-trampolines.dylib`, `-not_for_dyld_shared_cache`, no arm64e slice); `imp_implementationWithBlock` dlopens it and remaps its text with `vm_remap`, which libSystem implements as `mach_vm_remap`. `mach/vm_param.h` (written) gives `VM_MEMORY_FOUNDATION` as 41, macOS's value. The test sources added for the review fixes (`libobjc_more.m`, `libobjc_noload.m`, `libobjc_dlerr.c`) are GPL-3.0-only and include no Apple code.
