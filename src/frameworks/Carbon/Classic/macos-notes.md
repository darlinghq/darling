# Classic and CFM Host Tests on macOS arm64

## Why low-4 GiB mappings fail on macOS arm64

On macOS arm64, Mach-O executables use a 4 GiB `__PAGEZERO` (`0x0..0x1_0000_0000`). Linking an arm64 binary with `-Wl,-pagezero_size,0x4000` is `SIGKILL`ed by XNU at `exec` (exit 137). As a result, `mmap` hints below 4 GiB (`0x10000000`, `0x30000000`, `0x50000000`, `0x70000000`) fail or land above `UINT32_MAX`, and `cfm_host_posix.c` rejects them (`cfm_posix_guest_address` requires `host == guest <= UINT32_MAX`).

Previously, `cfm_host_posix`, `cfm_file`, `cfm_rm_real`, `cfm_main`, and `cfm_m68k_launch` exited 77 (`SKIP: no low addresses to map the guest at`) when a low-4 GiB mapping was refused. They now fall back to `cfm_posix_init_window` when low 4 GiB is unavailable (leaving Linux `host == guest` behavior unchanged); if window reservation itself fails, `cfm_m68k_launch` exits 77 (`SKIP: no low addresses or guest window to map the guest at`), while the other four fail.

## Implemented guest-base window support

`cfm_host_posix.{h,c}` and `darling_ppc.cpp` now decouple guest 32-bit addresses from host 64-bit pointers while keeping `guest_base == 0` (`window_size == 0` in `struct cfm_posix`) identical to the existing Linux low-4 GiB path:

1. `cfm_posix_init_window` reserves a `PROT_NONE` window of `1..2^32` bytes (rounded up to host page size) plus one trailing `PROT_NONE` guard page at `guest_base + window_size` (never mapped, protected or unmapped by the host) at an OS-chosen `uintptr_t guest_base`; `cfm_posix_destroy_window` releases it and destroys its mutex.
2. Windowed `host->map` uses `MAP_FIXED` inside `[guest_base, guest_base + window_size)` (starting at guest offset `page` when `hint == 0`) and windowed `host->unmap` restores unmapped ranges to `PROT_NONE` so no other mapping can claim the hole.
3. `cfm_posix_host_to_guest` and `cfm_posix_guest_to_host` translate between 32-bit guest offsets and host pointers; `posix_lookup` validates `dlsym` addresses via `cfm_posix_host_to_guest` (rejecting symbols outside the window). Host-side `cfm_gate_dispatch` / `dlsym` thunks remain unimplemented (`cfm_posix_set_bridge` still takes `uint32_t dispatch`).
4. On Apple Silicon (`__APPLE__ && __arm64__`), windowed `posix_protect` clears host `PROT_EXEC` on `WX`/`RWX` requests because W^X forbids `RWX` on non-`MAP_JIT` anon pages and emulated guest code is data.
5. `emu_ppc_backend.h` leaves `EMU_PPC_BACKEND_ABI_VERSION` unchanged and adds optional `darling_ppc_set_guest_base(base, caller_owns_guard)` and `darling_ppc_guest_base()` hooks (a base other than 0 must be above `UINT32_MAX`, aligned to 4096 bytes, and leave room for the guard page: `UINTPTR_MAX - base >= 2^32 + 4095`, and rejecting changes to `(base, caller_owns_guard != 0)` once locked); when `base != 0`, `GuestRange` intersects host addresses strictly with `[base, base + 2^32)` and caps the clamped length at `UINT32_MAX`.
6. `cfm_posix_reserve_low` in a window opens guest `0x10000..0x1000000` as zero-filled read-write memory (a classic program's RAM below 16 MiB). It must come before the first map. Without a hint, maps go above 16 MiB until `place_low`, then from 4 MiB. Maps placed in the range replace its pages, `unmap` puts zero-filled ones back, and no map lies across either end. A window of 16 MiB or less is left alone.
7. `tests/ppc-cfm/cfm_low_probe.h` adds a macOS `vm_region_64` permission helper (`cfm_test_region_perms`) replacing `/proc/self/maps` on macOS (Linux `#else` paths remain in `check_host_posix.c` and `check_file.c`).

## Verification (macOS arm64, Release `-O3`, zero `-O0`, zero `sudo`)

All five previously skipped low-4 GiB host tests pass over `cfm_posix_init_window` (`ctest --test-dir build-macos/pef-tests -R "^(cfm_host_posix|cfm_file|cfm_rm_real|cfm_main|cfm_m68k_launch)$" --output-on-failure -V`, 310/310 checks, 0 failures):

- `cfm_host_posix`: `PASS: 117 checks, 0 failures` (includes unconditional `test_window_mode()` and `test_window_low_memory()`; the unrelated `test_resources` lookup check skips on hosts with `/System/Library/Frameworks/CoreServices.framework`).
- `cfm_file`: `PASS: 38 checks, 0 failures`
- `cfm_rm_real`: `PASS: 28 checks, 0 failures`
- `cfm_main`: `PASS: 83 checks, 0 failures`
- `cfm_m68k_launch`: `PASS: 44 checks, 0 failures`

`darling_ppc.cpp` syntax-checked cleanly (`-std=c++23 -Wall -Wextra -fsyntax-only`, 0 warnings in modified files; not compiled, linked, or runtime-tested on macOS) against local `dolphin-ppc` headers; `emu_ppc_backend.h` syntax-checked cleanly as C11 (`-Wall -Wextra -Werror`).

## Remaining four `MAP_FIXED_NOREPLACE` tests ported (PR #83)

All four remaining `tests/ppc-cfm/` files that used Linux-only `MAP_FIXED_NOREPLACE` now support guest-base window mode while preserving the Linux low-4 GiB path:

1. `tests/ppc-cfm/check_pkg3.c`: uses `cfm_test_probe_low_space` and falls back to `cfm_posix_init_window` (`WIN_SIZE = 16 MiB`, `WIN_HINT = 0x00100000u`) with `cfm_posix_guest_to_host` and macOS `vm_region_64` checks (`test_window_mode`). In windowed mode, `Status` skips explicitly because `src/frameworks/Carbon/LaunchCFMApp/cfm_classic_calls.c:video_driver_pb` still casts `uint32_t pb` directly to `(uint8_t *)(uintptr_t)pb` instead of calling `env->guest`.
2. `tests/ppc-cfm/check_m68k_call.c`: translates `read32`, `read16`, and `fx68_put32` through `cfm_posix_guest_to_host`, formats the expected fault address dynamically (`0x%08x`), guards `MAP_FIXED_NOREPLACE` in `make_hole()` (using `host.map` + `mprotect(..., PROT_NONE)` in window mode), and falls back to a window (4 GiB since "The CFM-68K call in a window", below).
3. `tests/ppc-cfm/check_m68k_imports.c`: same guest-pointer translation, `br_guest` window bounds checks, `make_hole()` fallback, and `test_dual_arch()` reusing `posix_state`'s window via `dhost = host; dhost.call = dual_ppc_host_call;` so `eng` and `dhost` share one guest address space.
4. `tests/ppc-cfm/pefrun.c`: reserves a `4 GiB + host_page` `PROT_NONE` window (with `PEFRUN_WINDOW_BYTES > SIZE_MAX - host_page` overflow guard) when `MAP_FIXED_NOREPLACE` or low-4 GiB space is unavailable, calls `darling_ppc_set_guest_base(base, 1)` (validating `darling_ppc_guest_base() == base`), maps `ARENA_BASE = 0x30000000u` inside the window with `MAP_FIXED`, passes host addresses (`arena`, `pefrun_host(...)`) and unstripped POSIX `prot` to `darling_ppc_protect` / `darling_ppc_invalidate` per `GuestRange`, and clears host `PROT_EXEC` only for `mprotect` on Apple Silicon `RWX` requests.

### Verification (Release `-O3`, `build-macos-classic`, zero `-O0`)

- Targeted ctest (`^(cfm_pkg3|cfm_host_posix|cfm_file|cfm_rm_real|cfm_main|cfm_m68k_launch)$`): **6/6 passed** (`403` checks, `0` failures; `cfm_pkg3`: `152 checks, 0 failures` with `Status` skipped due to `video_driver_pb`).
- Full `pef-tests` ctest (`55` tests): **48 passed, 5 skipped** (`cfm_callbacks_fresh`, `cfm_stdclib_asm`, `cfm_upp`, `cfm_call`, `cfm_gate`), **2 pre-existing failures** (`cfm_resfork`: 43/45 checks, 2 sidecar/temp-file checks; `cfm_memfrag`: ELF-only `-Wl,--wrap=pthread_mutex_unlock` link error on macOS), both fixed since, see below.
- Syntax checks (`-O3 -Wall -Wextra -Wpedantic -D_DARWIN_C_SOURCE -fsyntax-only`): `pefrun.c`, `check_m68k_call.c`, and `check_m68k_imports.c` passed cleanly with zero errors and zero new warnings (only pre-existing missing-field-initializer and unused-`read16` warnings).

### Remaining runtime blockers on macOS arm64

- `check_pkg3` `Status` check: `src/frameworks/Carbon/LaunchCFMApp/cfm_classic_calls.c:video_driver_pb` needs `env->guest` translation instead of raw `(uint8_t *)(uintptr_t)pb`.
- `pefrun.c`: `darling-dolphin-ppc` (`PEF_RUN_DOLPHIN_DIR`) is not checked out on this machine.

## `cfm_resfork` and `cfm_memfrag` on macOS

Both failed on arm64 and on x86_64 (Rosetta 2) and passed on Linux. Both were faults of the tests, not of LaunchCFMApp.

- `cfm_resfork` failed 2 of 45 checks. `cfm_resfork.c` passes the application's path through `realpath`, and the test compared the answer
  with the unresolved path. macOS puts `$TMPDIR` under `/var`, a symbolic link to `/private/var`. The test now expects the resolved path,
  and one more check opens an application through a symbolic link, so Linux covers this as well.
- `cfm_memfrag` did not link (`ld: unknown options: --wrap=pthread_mutex_unlock`). On macOS the test now defines `pthread_mutex_unlock`
  itself and passes the call on to the system's. ELF builds keep `--wrap`.

## The CFM-68K call in a window

`cfm_m68k_call` and `cfm_m68k_imports` run on macOS (arm64, and x86_64 under Rosetta 2). What stopped them:

- `src/external/moira` and `src/external/multiversal` were not checked out, so the engine and the imports test were not built.
- `cfm_m68k.c` made its engine with `m68k_create`, which takes a guest address for a host address: both tests crashed (SIGSEGV) in the
  engine's constructor. It used guest addresses as host pointers in three more places: a caller's stub page with no host address, the probe
  of a page outside the engine's region, and the pointer that `cfm_m68k_read_guest` and `cfm_m68k_write_guest` copy through.
- The tests' windows had 64 MiB. The engine needs 4 GiB and a page, all reserved, as a guest address can be any 32-bit number.
- A test whose engine could not be created exited 77, so a refused window would have shown as a skip. It is a failure now, and so is a
  window that cannot be opened. The tests use a window on their own only if no low address is free.

`cfm_host.guest_base` and `cfm_host.guest_reserved` say where guest memory is and how much is reserved from there up.
`cfm_posix_init_window` sets them, and they are 0 without a window. With a base, `cfm_m68k.c` makes its engine with `m68k_create_window`. That
call is not compiled into the 32-bit PowerPC LaunchCFMApp, where a guest address is a host address and `cfm_m68k_dyn.c` has no such function.
A window that does not hold all 32-bit addresses, or a stub page that ends above 4 GiB, is refused before anything is written.

`cfm_test_engine_window` (`tests/ppc-cfm/cfm_low_probe.h`) opens the tests' window at a host address that is no multiple of 4 GiB. On Linux
`cfm_m68k_call_window` and `cfm_m68k_imports_window` run the same two programs in a window (`CLASSIC_TEST_WINDOW=1`).

Not done:

- `cfm_mm68k.c` (Mixed Mode between PowerPC and 68K code) takes the low memory of `config.tb` only when its host address is below 4 GiB. In a
  window, with no `config.lowmem`, it has none: every access of its own below `LOWMEM_END` is refused, and the write of `CurrentA5` when the
  engine is made fails without a word.
- `tests/ppc-cfm/pefrun.c` can put its arena in a window of its own, but its `cfm_host` leaves `guest_base` at 0. `run_m68k_call.c`
  (`cfm_ppc_to_m68k`) and `run_mm68k.c` (`cfm_mixedmode68k_*`) make their 68k engine over that host, so in such a window they would call
  `m68k_create` with base 0. Both need the PowerPC backend, which is not built on macOS yet.

## The Classic tests that assumed low host addresses

`classic_callable`, `classic_print`, `classic_files`, `classic_windows`, `classic_launch` and `classic_components` run on macOS (arm64, and
x86_64 under Rosetta 2). What stopped them:

- `classic_callable` used `pthread_barrier_t`, which macOS does not have. The test has a start gate of its own.
- `classic_print`, `classic_files` and `classic_windows` did not compile (`MAP_FIXED_NOREPLACE`). `cfm_test_guest_memory`
  (`tests/ppc-cfm/cfm_low_probe.h`) gives them guest memory at low host addresses, or in a window. `classic_windows` also needed another way
  to replace four functions than `--wrap`.
- `classic_launch` had no low arena. In a window the launcher itself was wrong: `classic_launch.c` set `classic_glue_env.base` to NULL, and
  `classic_carbon_host.c` compared host addresses with guest limits. Both use `cfm_host.guest_base` now.
- `classic_components` jumped to 0x69014. The Component Manager's parameters are 32 bits wide, and `classic_components.c` stored the native
  function of a 68k movie controller filter in one, cut to 32 bits. It refuses the request now (`badComponentSelector`). A 64-bit host has no
  way to pass such a filter yet: the test says so and does not run the filters there.

A pointer field of a record holds a guest address, whoever reads it. The File Manager calls, the window calls, the print
records and the window table of `classic_glue.c` translate their fields with the base of `classic_glue_env`. A name buffer
that a parameter block names must have a guest address as well. With a base each launch maps a block for them, outside the program's heap: an
allocation there may move the program's record or name while the call runs.

On Linux the `_window` variants run the same programs with `CLASSIC_TEST_WINDOW=1`, and `classic_components_high` runs the refusal.

Not done:

- These files still take a guest address for a host address, or write a host address cut to 32 bits: `classic_menus.c`, `classic_init.c`,
  `classic_qd_carbon.c`, `classic_qdprocs.c`, `classic_procs.c`, `classic_video.c`, `classic_sound.c` (`host_header`), `classic_sounddrv.c`
  and `classic_run.c` (the buffers of a call to a PowerPC routine). An application that is launched over a guest base is prepared, but these
  parts of its Toolbox do not work there.
- `named_dir` in `classic_files.c` (`PBOpenWD` with a name) puts a buffer of the native stack into a parameter block.
- `classic_GetGWorld` in `classic_windows.c` hands the program's 4-byte variable to `GetGWorld`, which writes a pointer of the host's size.
- `wdef_resolve` in `classic_windows.c`, `print_record` in `classic_print.c` and `classic_menus.c` read master pointers of handles, which are 8
  bytes in a native 64-bit heap and 4 in the program's.
- `classic_sounddrv` does not compile on macOS (`MAP_FIXED_NOREPLACE`).
- `classic_floppy.c` reads the buffer of a read (`ioBuffer`, a guest address) as a host pointer, although it has `guest_ptr` for it, and `classic_video.c`
  and `classic_sounddrv.c` read and write the same parameter block fields the same way.
- `event_dialog` and `classic_DialogSelect` in `classic_dialogs.c` put a host window pointer, cut to 32 bits, into the message of the event that Darling's
  Dialog Manager takes, and read one back; `event_window` in `classic_windows.c` reads the message of an event from Darling as a guest address of the
  alias table. The two agree only where Darling's windows are in the first 4 GiB.
- The routines that a PowerPC program imports from `classic_menus.c` refuse in a window (paramErr, or 0), as they take guest words for pointers.
