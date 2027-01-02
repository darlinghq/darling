# mldr/macos: Darling's launcher for an arm64 macOS host (experimental)

This directory, with `../emu/{ppc,m68k,fex}/macos/` and `tests/mldr/macos/`, holds an experimental proof of concept of the *launcher half* of Darling for a macOS host:
it maps Mach-O images with raw system calls (no host libc, no host dyld), applies rebases and non-lazy
binds, supplies a tiny private libSystem, gives guests 4 KiB pages on top of the host's 16 KiB pages,
and has small harnesses that run hand-assembled PowerPC, 68k and x86_64 guests on the CPU engines Darling
already uses on Linux. It is not a port of Darling: there is no dyld, no Darling userland and no
darlingserver here, and a guest sees one flat address space and two or three system calls.

**It is not built by Darling's main CMake build and nothing in the Linux build references it.** Every part
is built and tested by its own shell script on an arm64 macOS machine. Several scripts download third-party
sources at run time (pinned by commit, see `PROVENANCE.md`); the Darling build itself never does.

## Layout and relation to `src/startup/mldr`

| Here (relative to this directory; `tests/` from the repo root) | Counterpart for the Linux host |
|---|---|
| `macho_map.c/.h` (Mach-O mapper), `binder.c/.h` (rebase and bind), `gmem.c/.h` (guest memory, see `GMEM.md`), `sys*.h` (raw syscalls) | `src/startup/mldr/{loader,commpage,stack}.c`; the universal-file walk is shared (`macho_map.c` includes `fat_slice.c`), as are the constants in `loader.h` |
| `launcher/prefix_account.{c,h}` (account files, `resolv.conf` links and a clean environment for a new prefix, before the handoff; test `prefix_account_unit.sh`) | `src/startup/darling.c` (`writeAccountFiles`, `formatPasswd`) |
| `libsystem/` (stand-in private `libSystem.B.dylib`) | none: on Linux the guest runs the real guest libSystem with `mldr/elfcalls` |
| `../emu/ppc/macos/` (PowerPC harness) | `src/startup/mldr/emu/ppc/` |
| `../emu/m68k/macos/` (68k harness) | `src/startup/mldr/emu/m68k/` |
| `../emu/fex/macos/` (x86_64 harness) | `src/startup/mldr/emu/fex/` |
| `tests/mldr/macos/` | `tests/mldr/` |
| `tests/mldr/macos/probes/toolchain/` | `tools/ppc-toolchain/` |

`PROVENANCE.md` lists the sources, licences and fetch pins of every part.

## Requirements

- An Apple-silicon (arm64) Mac, native, not under Rosetta. Every script exits with status 2 on anything
  else. Only the mapper test has an optional x86_64 leg (needs Rosetta, `RUN_X86_ROSETTA=1`).
- Xcode or the Command Line Tools (clang, `codesign`, `otool`, `xcrun`), python3, git.
- `cmake` and `ninja` for the PowerPC part and the FEX part (`brew install cmake ninja`); the PowerPC part
  also needs the `fmt` library that Dolphin's cores link (`brew install fmt`, or any install that
  `find_package(fmt)` finds through `fmt_ROOT`); the FEX part also needs `perl`.
- Network access on the first run of the ppc, fex and toolchain parts (git clones; the toolchain part
  also downloads a GCC tarball when `BUILD_GCC=1`). The 68k part needs the `src/external/moira`
  submodule (`git submodule update --init src/external/moira`).
- The toolchain probe with `BUILD_GCC=1` also needs Homebrew `gmp`, `mpfr` and `libmpc`.

All scripts write to `build-macos/` in the repository (ignored by git) unless `OUT` says otherwise, and do
not install anything. Run them from any directory.

The suites that run guests under the guest dyld (`libdispatch_run.sh`, `mach_m3.sh`, `mach_m4.sh`, `mach_m6.sh`
and the `libsystem_*.sh` ones that need it) do not build it. Build it with `dyld-port/build.sh` first, or set
`PREBUILT_DYLD_DIR` to the directory of an existing build. (macOS drops `DYLD_OUT` from the environment of
`/bin/bash` scripts, as it does every `DYLD_*` variable.)

### Shared source caches

A tree with a file `.shared-cache` in it, or in a parent directory, is shared: the `fetch.sh` scripts only
verify it. These refuse a shared output directory: the dyld, libc++abi, libc++, libdispatch, libSystem and
machsrv builds and `build_libc.sh`; `dyld-port/run.sh`; the ppc `run.sh` and the toolchain probe; the FEX
`run.sh` (any shared `OUT` or `HOST_OUT`); and among the suites in `tests/mldr/macos/`, `run.sh`, those that
source `mach_common.sh`, `libdispatch_run.sh`, `libsystem_mach_ext.sh` and `mach_m6.sh`. The other scripts are
not guarded: only the write protection stops them. FEX's `fetch.sh` does not check either; it only creates a
new tree, and its `run.sh` refuses to have it create one in a shared tree.
`refresh_cache.sh --protect DIR` marks `DIR` and removes write permission. `refresh_cache.sh DIR` is how to
update it: it runs the fetch scripts on `DIR/dyld-ext` and `DIR/musl` and removes write permission again, also
when they fail. It does not replace a source that is at another commit: after a pin moves, `chmod u+w` the old
source and the directory that holds it, rename the source, and refresh. An interrupted fetch leaves a
`NAME.partial` beside the sources, which the next refresh reports: `chmod -R u+w` it and the directory that
holds it, remove it, and refresh. A refresh that was ended with SIGKILL leaves the cache writable; running it
again protects it. A second refresh of the same directory at the same time is refused (the lock is
`DIR.refresh-lock`).

## Building and testing each part

Each script prints `FAIL:` lines and exits non-zero on failure. Times are rough.

| Part | Command | What it does |
|---|---|---|
| mapper, binder, libsystem | `tests/mldr/macos/run.sh` | Builds `macho_map.c` for arm64 (and x86_64 with `RUN_X86_ROSETTA=1`), checks the object has no undefined symbols, maps crafted valid and invalid images (overlaps, W+X, bad load commands, fat tables), then runs the binder and libsystem legs below. Needs a prebuilt guest dyld (`PREBUILT_DYLD_DIR`, above), and stops at once without one. |
| mapper `QUIRK` | included in the above (`quirk_exec_mmap.c`) | Pins the host behaviour behind the one `QUIRK:` in `macho_map.c`. |
| binder only | `tests/mldr/macos/binder_run.sh` | Binder tests and, with `python3 -I tests/mldr/macos/binder_probes.py`, the mutation probes. |
| libsystem only | `tests/mldr/macos/libsystem_run.sh` | Builds `libsystem/` and runs a guest against it; `libsystem_probes.sh` holds mutation probes. |
| shared cache guard | `tests/mldr/macos/shared_cache.sh` | Offline, on repositories it makes itself: shared trees are only read, suites without a prebuilt dyld refuse, `refresh_cache.sh` protects again. Under a minute. |
| gmem | `tests/mldr/macos/gmem_run.sh` | Builds `gmem.c` freestanding and runs randomized operation tests (`GMEM_OPS`, default 20000); mutation probes with `python3 -I tests/mldr/macos/gmem_probes.py`. |
| m68k | `src/startup/mldr/emu/m68k/macos/run.sh` | Builds Moira from the submodule, builds `m68k_host`, runs the hand-assembled guests and mutation probes. |
| ppc | `src/startup/mldr/emu/ppc/macos/run.sh` | Clones darling-dolphin-ppc at the pinned commit, applies `dolphin-ppc-darwin.patch`, builds `ppc_host` with CMake and Ninja, runs the guests on the interpreter, cached and JIT cores (`CORES="interpreter"` to limit). Set `DOLPHIN_PPC_SRC` to reuse a local clone (it is copied). A few minutes. |
| fex | `src/startup/mldr/emu/fex/macos/run.sh` | Fetches FEX (Darwin port) and four externals at pinned commits (`fetch.sh`), builds FEXCore and `fex_host`, runs hand-assembled x86_64 guests. Many minutes. |
| toolchain probe | `tests/mldr/macos/probes/toolchain/run.sh` | Builds cctools-port's `ld64` and `as` for i386 and ppc and links test executables. `BUILD_GCC=1` also builds the pinned GCC for ppc. Long with GCC. |

The mutation probes (`*_probes.*`, `mutate.py`) break one thing in a scratch copy and require the test to
notice; a probe that fails to build counts as a probe error, never as a catch.

### Patch for the PowerPC engine

`../emu/ppc/macos/dolphin-ppc-darwin.patch` applies to the commit of darling-dolphin-ppc that Darling pins at
`src/external/dolphin-ppc` (the same commit as `PIN` in `../emu/ppc/macos/run.sh`). When the pin moves, check
`git -C <dolphin clone> checkout <pin> && git apply --check <patch>`; if it no longer applies, regenerate
the patch against the new commit and update `PIN` in `run.sh` and in `PROVENANCE.md`.

## What is shared with the Linux host and what is not

The CPU engines are the same ones the Linux launcher uses (Dolphin's PowerPC cores, Moira, FEXCore), but
the glue differs, because the Linux glue assumes Linux memory and signal behaviour.

| Piece | Status |
|---|---|
| ppc: register conversion (`emu_ppc_cpu` and the core's state), the `PowerPC::Host` that forwards system calls, exceptions and interrupts to `emu_ppc_host_ops`, and the host fault handler | **Shared**: `src/startup/mldr/emu/ppc/backend/darling_ppc_common.h`, included by Linux's `darling_ppc.cpp` and by `../emu/ppc/macos/darwin_ppc.cpp`. The only per-OS difference in it is the Linux-only `SI_KERNEL` signal code, guarded by `#ifdef`. |
| ppc: the guest memory base | **Different**. Linux's backend puts the guest at the process's low 4 GiB (base 0). arm64 macOS gives a process no memory there (`__PAGEZERO` is 4 GiB), so `darwin_ppc_run` takes the base of a 4 GiB window. The Linux-only entry points `darling_ppc_interrupt`, `_invalidate`, `_protect` are not provided here yet. |
| ppc: `ppc_host.c` (Mach-O loader, syscalls, stdout) vs `emu_ppc.c` and friends | **Different**: the harness loads a flat PowerPC Mach-O and serves two or three system calls, where `emu_ppc.c` is a full process layer (commpage, signals, hostlib, tracing, Darling's syscall tables). |
| m68k: `m68k_host.cpp` vs `emu_m68k.cpp` | **Different**, nothing to share. The harness is a bounded 1 MiB RAM with a TRAP #0 ABI that subclasses Moira directly (address errors and the disassembler on, big-endian RAM array). `emu_m68k.cpp` maps the guest into the process's low 4 GiB with a signal-based fault guard, the SANE/FPU layer and tracing, behind the `emu_m68k.h` C interface. They share only the engine. |
| fex: `fex_host.cpp` vs `darling_fexcore_adapter.cpp` | **Different**. The few matching lines (guest segment set-up, the guarded call-return stack) are about ten lines each and differ in page size, error handling and 32-bit mode; the rest does not match: guest base is a 64 GiB window aligned to 4 GiB instead of the low 4 GiB, host features come from `hw.optional.arm.FEAT_*` sysctls (`FEX::FetchHostFeatures` reads ID registers that raise SIGILL on macOS), guest system calls are the Darwin x86_64 ones from a flat image, and the signal delegator is FEXCore's empty one (Darling's `darling_fexcore_signals.cpp` and `_sigframe.cpp` are written against Linux `ucontext_t`). Sharing those would mean changing the Linux adapter for no gain, so it is not done. |
| mapper, binder, gmem | **Different** from `src/startup/mldr/loader.c`: freestanding, raw syscalls, no host libc, 4 KiB guest pages over 16 KiB host pages. The Linux loader runs on glibc and relies on 4 KiB host pages. |

## Host seams and ARCH_LINT (owner rule 4: no new arm64-host assumptions)

The host's own facts live in `host/`, one header per seam, each selecting on `__aarch64__` or `__x86_64__` (anything else is an `#error`):

| Header | Owns | Caller today |
|---|---|---|
| `ha_trap.h` | which raw-syscall shim the host uses (`sys_host.h` forwards here); the trap instruction lives in the shim | every includer of `sys_host.h` |
| `ha_page.h` | host page size | `gmem.h`, `dyld-port/launch.c`, `ppc_host.c` |
| `ha_jit.h` | instruction-cache maintenance for written code | `gmem.c` |
| `ha_abi.h` | the jump into a guest entry point | `dyld-port/launch.c` |
| `ha_tsd.h` | word N of the calling thread's host TSD block (slot 8 must be 0 at guest entry) | `launcher/prefix_account` test |
| `ha_cpu.h` | CPU name (`HA_CPU_NAME`) | `ppc_host.c`, `dmac/dmac.c` |
| `ha_emu.h` | the guest arch that runs natively (`HA_EMU_NATIVE_GUEST`); the engine per guest is `dmac_engine_for` in `dmac/dmac_pick.c` | `macho_map.c` (host row), `dmac/dmac.c` |

`ha_time.h` does not exist yet: every timebase reader on this base is arm64 guest code (`libsystem`, `rt`), which is a guest fact and stays out of the seams. The first host-side timebase reader adds the header; `ha_tsd.h` is the host-side TSD reader.

Scripts source `host/host_arch.sh`: it sets `HOST_ARCH` (arm64 or x86_64, fails loudly on anything else). Host tools (launcher, mapper objects, machsrv, host probes) build with `-arch "$HOST_ARCH"`; guest builds keep `-arch arm64`. A script that needs an arm64 host says why: `require_host_arch arm64 "FEX is arm64-host only"`.

`tests/mldr/macos/arch_lint.sh` fails on arm64-host idioms (`tpidrro_el0`, `cntvct_el0`, `cntfrq_el0`, `svc #0x80`, `dc cvau`, `ic ivau`, 16 KiB page constants, `__darwin_arm_`, `hw.optional.arm`, `__aarch64__`, `uname -m`, `-arch arm64`, `-target arm64`, `/opt/homebrew`) outside `host/`, the guest trees (`libsystem/`, `libcxx*/`, `libdispatch/`, `dyld-port/{rt,shim,shim-sdk,patches}/`) and lines marked `arch-lint: guest`. Hits already in `arch_lint.baseline` (file plus whitespace-normalised line, counted per occurrence) pass; a new one fails. The baseline only shrinks: fix a hit by taking the value from a seam, then run `arch_lint.sh --update`. `arch_lint.sh --self-test` proves a planted hit fails and a fixed one passes.

## dmac: one front end for the engines

`dmac run [--arch arm64|x86_64|i386|ppc] [--engines DIR] [--root DIR [--vchroot] | --prefix DIR [--vchroot]] [--no-vchroot] [--libsystem DYLIB] [--dylib GUEST_PATH=HOST_PATH]... [--alarm S] [--print-engine] PROG [ARG...]`
reads the Mach-O header (thin or fat) of PROG, picks the engine, and `execv`s it, so the PID and the engine's
status are the status. Build it with `dmac/build.sh`; tests are `tests/mldr/macos/dmac/{pick.sh,argv_test.sh,prefix_start.sh,run.sh,libsys.sh,multidylib.sh,bundle.sh,corpora.sh,diff_test.sh}`,
all run by `ci.sh`.

- Engines come from `--engines`, `$DMAC_ENGINES` or `build-macos`. A guest of the host's own arch runs in-process,
  every other one under an emulator host (`dmac_engine_for`, keyed on `HA_EMU_NATIVE_GUEST`):

  | Guest | arm64 host | x86_64 host |
  |---|---|---|
  | arm64 | `dyld/out/test/launch` with `dyld` | none yet (67) |
  | x86_64 | `fex/fex_host --mode x86_64` | `dyld/out/test/launch` with `dyld` (no x86_64 guest dyld is built yet) |
  | i386 | `fex/fex_host --mode i386` | none yet (67) |
  | ppc | `ppc/build/ppcg_host` | `ppc/build/ppcg_host` (its build needs an arm64 host until Jit64 is wired) |

  A missing engine exits 67 and names the build command, if a script builds it on this host. dmac never builds, searches PATH or uses Rosetta.
  Before `execv` dmac reads the first bytes of the engine files: a Mach-O (thin or fat) host tool (`launch`, `fex_host`,
  `ppcg_host`) must hold a slice of the host's arch, and the guest `dyld` (always a Mach-O, which must be readable and a regular file) one of the guest's. Otherwise it exits 67 naming the file,
  the arch found and the arch needed (`dyld X: contains arm64, needs x86_64`), or the defect of the wanted fat row. A host tool that starts with `#!` (a
  wrapper script, which the kernel runs) is not judged, nor is one that dmac cannot read or that is not a regular file:
  execv decides, as it needs only the execute permission. Any other file that is not Mach-O is refused. The tests' stub engines are scripts, with a real Mach-O header of the
  host's arch as their `dyld`. A wrong-arch engine that the kernel would have run through Rosetta 2 is now refused (dmac never uses Rosetta). The check is a read before the `execv`, so a file replaced in between is the engine's
  error to report, not prevented. `--print-engine` only shows the argv and does not look at the engine files.
- A fat file is tried native arch first, then in the order arm64, x86_64, i386, ppc, whether or not this host has an
  engine for the slice; only the first row of a cputype counts and a defective
  row is an error, never a fallback. `--arch` forces one. arm64e is passed through to the launcher.
- `--dylib GUEST_PATH=HOST_PATH` (repeatable, emulated guests only) maps a dylib the guest loads by install name to a
  host file. dmac forwards every one in the order given. It refuses with 64, as the engines do with their status 70, a
  spec without `=`, an empty or relative guest path, a guest path of 1024 bytes or more (`MACHO_NAME_MAX`, from
  `macho_map.h`, which both engines include), an empty host path, a second mapping of one guest path and more than 8
  mappings (`DMAC_DYLIB_MAX`; `fex_host` has `kMaxDylibs` and `ppcg_host` `MAX_DYLIBS`, and `argv_test.sh` fails if either
  differs). An empty `--libsystem` value is refused the same way. Whether the host file exists is the engine's to say. `--libsystem L`
  is one of the 8 and is the same mapping as `--dylib /usr/lib/libSystem.B.dylib=L`; a guest or dylib that loads
  libSystem needs one of the two.
- `--vchroot` (needs `--root DIR`) makes the guest's paths resolve inside DIR: in the private libSystem for a native guest (the
  launcher, `dyld-port/launch.c`, sets it up), in the engine itself for an emulated one. PROG is still a host path; an engine with
  `--root` refuses one outside DIR with 70, and takes libraries without a `--dylib` from DIR. When the caller's cwd is
  outside DIR the launcher or the engine changes it to DIR, so a relative path among the guest's arguments then means one under
  DIR; an absolute one always does, except `/dev/null` and the few other devices `libsystem_vchroot.c` passes through.
- An emulated application (a `.app` bundle, or a program whose real path lies in one) is refused with 64 without
  `--root DIR --vchroot`, because it would delete and write in the real home folder. `--no-vchroot` starts it all the same; the tests use it. A native guest ignores standalone `--no-vchroot` (pairing it with `--vchroot` is still exit 64). `--print-engine` skips this refusal.
- `--prefix DIR` (native guests only; the same folder as `--root DIR`, which it sets) is for a prefix dmac may write into. It
  refuses with 64, naming the resolved path: a folder that is missing or no folder, the home folder (from `HOME` and from
  the account database) and every folder that holds it, so `/Users` and `/` too (a folder inside it is fine); `/Users` and every folder that holds it are refused whatever is known about the account; the folders are compared by device and inode under both names macOS gives them (`/Users/x` and `/System/Volumes/Data/Users/x`, joined by a firmlink), so `/System/Volumes/Data`, `/System/Volumes` and `/System` are refused as well; a second `--prefix`, a
  `--root` that resolves to another folder, and an emulated guest. The resolved path is what the engine gets as `--root`.
  Order: the arguments, the guest and the engine files are checked first (64 to 68), so a refused start writes nothing; then
  the launcher's `pfx_prepare` writes the account files and links that DIR lacks and scrubs the launchd variables from dmac's
  environment; then dmac calls `execv`, whose environment is that one. dmac has one thread until then (the account lookup forks).
  A check that cannot be made refuses too, with a message that says which call failed and not that the folder is a home folder: a
  `HOME` that cannot be resolved (other than because it does not exist), or a folder above home that cannot be examined. Where the
  host account cannot be asked (below machsrv) only `HOME` protects the home folder, so then `HOME` must be set and name a folder
  that exists, a folder directly inside `/Users` is refused, a prefix that has all three account files starts (no account file is
  written; the `resolv.conf` links and `private/var/run` are still made when they are missing) and one that lacks a file is
  refused. A home folder that is itself a link is checked under the name as given as well. `--prefix` is refused with a real or
  effective uid of 0 (under sudo the account's home is root's, and the user's own home would be accepted).
  Limits of that check: a home folder reached through two or more links is walked by the name given and by the folder it resolves
  to, so the folder that holds only the middle link is accepted (it holds only a link, and nothing is written into the home folder
  through it). With no account known and `HOME` naming another folder that exists, a home folder that is not directly inside
  `/Users`, or a folder that holds one, is accepted when it has the three account files, and the `resolv.conf` links are then
  written into it; `HOME` is all there is to check against.
  The registered Mach ports are not emptied before the `execv` yet; that comes with core's helper.
  A prefix that has its account files is not changed except for the two `resolv.conf` links and `private/var/run`, which are made when they are missing. Plain `--root` never writes into DIR.
- `fex_host` and `ppcg_host` stop a guest after 10 s with status 70; `--alarm S` changes it and
  `--print-engine` shows the exact argv and the default: a line `arch A`, then one `arg X` line per engine argument
  (engine, its options, the guest path, the guest's arguments), then a `note:` line for the default alarm.
- Exit codes, each with a `dmac:` prefix on stderr (guests may exit 64-69 too; the prefix tells them apart):
  64 usage (also a `--dylib` the engines would refuse, `--libsystem`, `--dylib` or `--alarm` on a native guest, `--prefix` on an emulated one,
  `--vchroot` without `--root` or beside `--no-vchroot`, an emulated application without `--vchroot` or `--no-vchroot`, a PROG starting with `--`),
  65 unrunnable (68k, PEF, ppc64, ELF, scripts, unknown cputype, no runnable slice), 66 malformed (truncated header,
  defective fat row, slice header that is not the row's arch or has the wrong byte order or width),
  67 engine not found, none for this guest on this host, an engine file without a slice of the arch it needs, a host tool that is neither Mach-O nor a `#!` script, or a dyld that cannot be read, 68 PROG unreadable, 69 `execv` failed, 71 bundle refused, 72 prefix not prepared (`--prefix` only: `pfx_prepare` failed, for instance the host account could not be read for a prefix that lacks its files; a file that only cannot be written is reported on stderr and the guest still starts) (70 is the engines' own fault status).
- A PROG that is a directory named `*.app` is a bundle: dmac reads `Contents/Info.plist` (XML, or binary `bplist00`),
  takes the top-level dict's `CFBundleExecutable` string and runs `<bundle as given>/Contents/MacOS/<name>` with the
  same arguments; that path is the guest's argv[0]. It exits 71 when the plist is missing, malformed or over 1 MiB,
  when the key is missing, repeated or not a string, when a binary plist has another version, a non-dict root, a key
  that is not a string, or any trailer field, offset, count or reference that does not fit the file, when the name has
  a NUL (a lone surrogate or a byte above 0x7f in a binary string too), is empty, `.`, `..` or holds a `/`, when the
  plist or the executable is not a regular file, and when either resolves outside the bundle's real path. A binary
  name may be ASCII (0x5) or UTF-16BE (0x6) and is used as UTF-8. Sources: Apple's Bundle Programming Guide and
  Information Property List Key Reference (layout and key), XML 1.0 (syntax) and the publicly documented bplist00
  layout; the binary reader is written clean-room from that description.
- Verified with all four engines built on an arm64 Mac: `run.sh` runs an arm64 hello, an x86_64 and an i386 hello,
  a fat i386+x86_64 file, and a ppc hello through the engine directly and through dmac with equal stdout, status and
  banner. `libsys.sh` runs guests linked to our private libSystem through the engine directly, through dmac with
  `--libsystem` (x86_64, i386, ppc) or `--root` (arm64), and, where one exists, as the host build of the same
  source: x86_64, i386 and ppc `hello` (status 0 and 7, stdout checked against the harness text, no host build),
  `libsystem_bsd.c` and `libc_test.c` (host builds), and three of `dyld-port/libc.sh`'s arm64 programs in four rows (status 0 and
  9, host builds). Every run must exit with the row's status and print no `FAIL` line, and status, stdout and the
  files left in its work dir must agree across the runs. Its inputs are the outputs of
  `tests/mldr/macos/{x86guest,i386guest,ppcguest}/run.sh`, `{x86_64,i386,ppc}_libc.sh` and `dyld-port/run.sh` + `libc.sh`. `multidylib.sh` does
  the same for `--dylib` with the guests of `tests/mldr/macos/{x86_64,i386,ppc}_multidylib.sh` (one to three dylibs
  besides libSystem, one over the loader's slide step; the arm64 build of the same source or the harness text as
  reference) and for `--root --vchroot` with the arm64 guest of `mach_m6.sh` in a copy of its root. `bundle.sh` checks the
  plist reading (XML and binary, the binary ones from `bplist_gen.py`) and runs every binary case again through `bplist_unit.sh`, which builds
  `dmac_bundle.c` with ASan and UBSan and gives each input an exact-size heap buffer. It also checks each refusal without an engine, then runs a bundle around one of those guests per arch through
  dmac with the same status, stdout and banner (arm64: stderr) as its executable.
- Differential harness `tests/mldr/macos/dmac/diff.sh`, sourced by case lists (`libsys.sh`, `multidylib.sh`, `corpora.sh`): a case
  runs a guest through `dmac run`, optionally straight through its engine, and a host build of the same source (or
  a fixed text), each with `env -i`, `umask 022` and a fresh copy of a fixture dir (each entry with its own fixed old time) as its cwd at the same path, and
  compares exit status, stdout and the file tree left behind (paths, types, permission bits, file sizes and
  content digests, symlink targets, hardlink groups inside the tree and the number of names a file has outside it,
  extended attributes with sizes and sha256, user-settable file flags, and modification times a program set
  explicitly, or a fixture file's time that changed). `known-issues.md` lists what is left out: access times (also
  one a guest sets), ACLs, owner and group, creation times. The time of a directory is compared when a program set it explicitly, like a file's. Status >= 128,
  or 70 with an engine message, is reported as an engine fault. The
  reference must be built for the host CPU; the harness never picks one. `diff_test.sh` checks the harness itself
  with shell-script guests and mutated copies (`DMAC_TEST_JOBS` caps the mutants run at once, `DMAC_TEST_CASE=NAME` runs one case; a run works in `OUT/diff_test.DATE.PID`, removes it when all passed and keeps it, with the logs and the folder of each mutant that was not killed, after a failure: remove those by hand; a mutant run below 1 GiB free fails with "disk full"). `corpora.sh` runs the x86_64, i386 and ppc CLI corpora
  (`*_cli_corpus.sh`) from their default output dirs, or `CORPUS_X86_64`, `CORPUS_I386` and `CORPUS_PPC`, with the
  engines under `ENGINES` (ppc under the interpreter and JIT cores).
- `tests/mldr/macos/dmac/inputs.sh [ARCH]...` builds every engine, private libSystem, guest and reference the tests
  above read, by running each part's harness in turn, on an arm64 host with the `BUILD_GCC=1 tests/mldr/macos/probes/toolchain/run.sh` toolchain
  (`LD64` for i386, `PPC_PREFIX` for ppc). Logs are in `build-macos/inputs-logs/`. After it, `REQUIRE=arm64,x86_64,i386,ppc tests/mldr/macos/dmac/ci.sh` needs no other input.
- `tests/mldr/macos/dmac/ci.sh [--set black|white|all] [--out DIR]` builds dmac, refuses to start below
  `MIN_FREE_GIB` (10) free where `DIR` is, runs every test above under a time bound in its own process group (killed
  whole on timeout), copies a failing test's log and output to `DIR/fail/`, and exits 0 only if all passed (with
  `REQUIRE`, a skipped arch or a skipped probe for it fails). It only wipes a `DIR` that is new, empty and listable, or an earlier
  ci.sh output. It prints the commit it tests, and for each engine and private libSystem the steps use (paths as in
  `paths.sh`) its first 12 SHA-256 digits or "missing", so a run against outdated files can be told from the log; it unsets
  `D_ONLY`, `DMAC_TEST_CASE` and `PPC_CORES`, which would shrink a step, and a counted step (argv) that passes 0 rows fails. `black` is the launch path as a user sees it: guest output, status and files through `dmac run` and
  dmac's documented exit codes and refusals (`run.sh`, `libsys.sh`, `multidylib.sh`, `bundle.sh`, `corpora.sh`), the acceptance set a
  replacement implementation must pass. `white` checks dmac's own implementation (`pick.sh`, `argv_test.sh`,
  `docs_check.sh`, `diff_test.sh`, `probes.py`); on an arm64 host with Rosetta 2 it also builds dmac for x86_64 and
  repeats `pick.sh` and `argv_test.sh` with it, which tests the host tool only, never a guest.

## Known limitations

- Experimental and a proof of concept: no dyld, no libSystem beyond seven functions, no Darling userland,
  one flat guest, two or three system calls per engine.
- Nothing runs in CI. All parts need an arm64 Mac and take from one to several minutes (ppc and fex build
  for many minutes).
- `fex_host` is not a sandbox: FEXCore's JIT adds the guest base to the full 64-bit guest address, so
  guest loads and stores can reach host memory outside the window. Only system call buffers are checked.
- A 4 KiB guest subrange cannot be protected on a 16 KiB host page. `gmem` models this with a per-4K table;
  guests that mix RW data and RX code in one 16 KiB page fail at the second request (see `GMEM.md`).
- The PowerPC engine's own tests fail on macOS in two Linux-specific cases and one `HostFault` case that
  was not investigated (see the header comment of `../emu/ppc/macos/darwin_ppc.cpp`).
- The ppc, fex and toolchain scripts download pinned third-party sources at run time. Some of what they
  fetch (FEX and its externals, Moira, cephes) needs `THIRD-PARTY-NOTICES.md` entries before any binary
  that contains it ships; see `PROVENANCE.md`.
- The cross toolchain probe's `ld64` is built with `-O0` for one file because `-O2` breaks option parsing
  with Apple clang 17 (cause unknown).
