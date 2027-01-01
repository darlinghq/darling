# Classic and CFM Host Tests on macOS arm64

## Why low-4 GiB mappings fail on macOS arm64

On macOS arm64, Mach-O executables use a 4 GiB `__PAGEZERO` (`0x0..0x1_0000_0000`). Linking an arm64 binary with `-Wl,-pagezero_size,0x4000` is `SIGKILL`ed by XNU at `exec` (exit 137). As a result, `mmap` hints below 4 GiB (`0x10000000`, `0x30000000`, `0x50000000`, `0x70000000`) fail or land above `UINT32_MAX`, and `cfm_host_posix.c` rejects them (`cfm_posix_guest_address` requires `host == guest <= UINT32_MAX`).

Previously, `cfm_host_posix`, `cfm_file`, `cfm_rm_real`, `cfm_main`, and `cfm_m68k_launch` exited 77 (`SKIP: no low addresses to map the guest at`) when a low-4 GiB mapping was refused. They now fall back to `cfm_posix_init_window` when low 4 GiB is unavailable (leaving Linux `host == guest` behavior unchanged); if window reservation itself fails, `cfm_m68k_launch` exits 77 (`SKIP: no low addresses or guest window to map the guest at`), while the other four fail.

## Implemented guest-base window support

`cfm_host_posix.{h,c}` and `darling_ppc.cpp` now decouple guest 32-bit addresses from host 64-bit pointers while keeping `guest_base == 0` (`window_size == 0` in `struct cfm_posix`) identical to the existing Linux low-4 GiB path:

1. `cfm_posix_init_window` reserves a `PROT_NONE` window of `1..2^32` bytes (rounded up to host page size) at an OS-chosen `uintptr_t guest_base`; `cfm_posix_destroy_window` releases it and destroys its mutex.
2. Windowed `host->map` uses `MAP_FIXED` inside `[guest_base, guest_base + window_size)` (starting at guest offset `page` when `hint == 0`) and windowed `host->unmap` restores unmapped ranges to `PROT_NONE` so no other mapping can claim the hole.
3. `cfm_posix_host_to_guest` and `cfm_posix_guest_to_host` translate between 32-bit guest offsets and host pointers; `posix_lookup` validates `dlsym` addresses via `cfm_posix_host_to_guest` (rejecting symbols outside the window). Host-side `cfm_gate_dispatch` / `dlsym` thunks remain unimplemented (`cfm_posix_set_bridge` still takes `uint32_t dispatch`).
4. On Apple Silicon (`__APPLE__ && __arm64__`), windowed `posix_protect` clears host `PROT_EXEC` on `WX`/`RWX` requests because W^X forbids `RWX` on non-`MAP_JIT` anon pages and emulated guest code is data.
5. `emu_ppc_backend.h` leaves `EMU_PPC_BACKEND_ABI_VERSION` unchanged and adds optional `darling_ppc_set_guest_base(base, caller_owns_guard)` and `darling_ppc_guest_base()` hooks (a base other than 0 must be above `UINT32_MAX`, aligned to 4096 bytes, and leave room for the guard page: `UINTPTR_MAX - base >= 2^32 + 4095`, and rejecting changes to `(base, caller_owns_guard != 0)` once locked); when `base != 0`, `GuestRange` intersects host addresses strictly with `[base, base + 2^32)` and caps the clamped length at `UINT32_MAX`.
6. `cfm_posix_reserve_low` in a window opens guest `0x10000..0x1000000` as zero-filled read-write memory (a classic program's RAM below 16 MiB). It must come before the first map. Without a hint, maps go above 16 MiB until `place_low`, then from 4 MiB. Maps placed in the range replace its pages, `unmap` puts zero-filled ones back, and no map lies across either end. A window of 16 MiB or less is left alone.
7. `tests/ppc-cfm/cfm_low_probe.h` adds a macOS `vm_region_64` permission helper (`cfm_test_region_perms`) replacing `/proc/self/maps` on macOS (Linux `#else` paths remain in `check_host_posix.c` and `check_file.c`).

## Verification (macOS arm64, Release `-O3`, zero `-O0`, zero `sudo`)

All five previously skipped low-4 GiB host tests pass over `cfm_posix_init_window` (`ctest --test-dir build-macos/pef-tests -R "^(cfm_host_posix|cfm_file|cfm_rm_real|cfm_main|cfm_m68k_launch)$" --output-on-failure -V`, 286/286 checks, 0 failures):

- `cfm_host_posix`: `PASS: 93 checks, 0 failures` (includes unconditional `test_window_mode()` and `test_window_low_memory()`; the unrelated `test_resources` lookup check skips on hosts with `/System/Library/Frameworks/CoreServices.framework`).
- `cfm_file`: `PASS: 38 checks, 0 failures`
- `cfm_rm_real`: `PASS: 28 checks, 0 failures`
- `cfm_main`: `PASS: 83 checks, 0 failures`
- `cfm_m68k_launch`: `PASS: 44 checks, 0 failures`

`darling_ppc.cpp` syntax-checked cleanly (`-std=c++23 -Wall -Wextra -fsyntax-only`, 0 warnings in modified files; not compiled, linked, or runtime-tested on macOS) against local `dolphin-ppc` headers; `emu_ppc_backend.h` syntax-checked cleanly as C11 (`-Wall -Wextra -Werror`).

## Remaining four `MAP_FIXED_NOREPLACE` tests ported (PR #83)

All four remaining `tests/ppc-cfm/` files that used Linux-only `MAP_FIXED_NOREPLACE` now support guest-base window mode while preserving the Linux low-4 GiB path:

1. `tests/ppc-cfm/check_pkg3.c`: uses `cfm_test_probe_low_space` and falls back to `cfm_posix_init_window` (`WIN_SIZE = 16 MiB`, `WIN_HINT = 0x00100000u`) with `cfm_posix_guest_to_host` and macOS `vm_region_64` checks (`test_window_mode`).
2. `tests/ppc-cfm/check_m68k_call.c`: translates `read32`, `read16`, and `fx68_put32` through `cfm_posix_guest_to_host`, formats the expected fault address dynamically (`0x%08x`), guards `MAP_FIXED_NOREPLACE` in `make_hole()` (using `host.map` + `mprotect(..., PROT_NONE)` in window mode), and falls back to `cfm_posix_init_window` (`64 MiB`, `0x00100000u`).
3. `tests/ppc-cfm/check_m68k_imports.c`: same guest-pointer translation, `br_guest` window bounds checks, `make_hole()` fallback, and `test_dual_arch()` reusing `posix_state`'s window via `dhost = host; dhost.call = dual_ppc_host_call;` so `eng` and `dhost` share one guest address space.
4. `tests/ppc-cfm/pefrun.c`: reserves a `4 GiB + host_page` `PROT_NONE` window (with `PEFRUN_WINDOW_BYTES > SIZE_MAX - host_page` overflow guard) when `MAP_FIXED_NOREPLACE` or low-4 GiB space is unavailable, calls `darling_ppc_set_guest_base(base, 1)` (validating `darling_ppc_guest_base() == base`), maps `ARENA_BASE = 0x30000000u` inside the window with `MAP_FIXED`, passes host addresses (`arena`, `pefrun_host(...)`) and unstripped POSIX `prot` to `darling_ppc_protect` / `darling_ppc_invalidate` per `GuestRange`, and clears host `PROT_EXEC` only for `mprotect` on Apple Silicon `RWX` requests.

### Verification (Release `-O3`, `build-macos-classic`, zero `-O0`)

- Targeted ctest (`^(cfm_pkg3|cfm_host_posix|cfm_file|cfm_rm_real|cfm_main|cfm_m68k_launch)$`): **6/6 passed** (`403` checks, `0` failures; `cfm_pkg3`: `152 checks, 0 failures` then, `156 checks, 0 failures` now on macOS, with its `Status` check in a window and three checks of a screen driver; `143` on Linux at base 0).
- Full `pef-tests` ctest (`55` tests): **48 passed, 5 skipped** (`cfm_callbacks_fresh`, `cfm_stdclib_asm`, `cfm_upp`, `cfm_call`, `cfm_gate`), **2 pre-existing failures** (`cfm_resfork`: 43/45 checks, 2 sidecar/temp-file checks; `cfm_memfrag`: ELF-only `-Wl,--wrap=pthread_mutex_unlock` link error on macOS), both fixed since, see below.
- Syntax checks (`-O3 -Wall -Wextra -Wpedantic -D_DARWIN_C_SOURCE -fsyntax-only`): `pefrun.c`, `check_m68k_call.c`, and `check_m68k_imports.c` passed cleanly with zero errors and zero new warnings (only pre-existing missing-field-initializer and unused-`read16` warnings).

### Remaining runtime blockers on macOS arm64

- `check_m68k_call` / `check_m68k_imports`: `src/external/moira` is an empty directory (0 entries) in this worktree, and `emu_m68k.cpp` (`libdarling-m68k`) plus `cfm_m68k.c` still assume `host == guest` below 4 GiB (no `guest_base` hook yet).
- `pefrun.c`: `darling-dolphin-ppc` (`PEF_RUN_DOLPHIN_DIR`) is not checked out on this machine.

`PEFRUN_WINDOW=1` puts the guest of `pefrun.c` in a window on Linux too; the `pef_window_*` tests run the harness's programs that way.

A host whose guest is in a window has three things to set, which the 32-bit process leaves out because a guest address is a host address there.
No product host sets any of them yet, only the tests do:

- `cfm_bridge_env.guest_address`, the reverse of `guest`.
- `cfm_toolbox_source.records`, a block of guest memory (4-byte aligned) for the queue headers, GetVBLQHdr's queue included, and the event queue element that programs get the address of. It needs `guest_address` beside it.
- `classic_video_bind`, both translations and a block for the gamma table and the one before it. `classic_launch.c` does not call it yet, so the screen's driver is still wrong for a 68k program in a window.

Two answers stay short of a real one in a window until their data is in guest memory: the driver's `cscGetPageBase` returns `statusErr` and its page count and mode calls give a base address of 0, and `LMGetFCBSPtr`, `GetVCBQHdr` and `GetDrvQHdr` return NIL.

Places that still take a host address for a guest address in a window, and are not fixed here (master's, since 62ec88cb68 and the records of `cfm_records.c`):

- `cfm_tb_info_scrap` (`cfm_toolbox.c`) casts the pointer that `classic_scrap_InfoScrap` returns, `low + at` in `classic_scrap.c`, to 32 bits; in a window the program reads something else. It should give `at`, or go through `cfm_tb_guest_address`.
- `cfm_records.c` turns window and event pointers into host pointers and back with a plain cast in several places (141 to 189, 252 to 297, 360)

## `cfm_resfork` and `cfm_memfrag` on macOS

Both failed on arm64 and on x86_64 (Rosetta 2) and passed on Linux. Both were faults of the tests, not of LaunchCFMApp.

- `cfm_resfork` failed 2 of 45 checks. `cfm_resfork.c` passes the application's path through `realpath`, and the test compared the answer
  with the unresolved path. macOS puts `$TMPDIR` under `/var`, a symbolic link to `/private/var`. The test now expects the resolved path,
  and one more check opens an application through a symbolic link, so Linux covers this as well.
- `cfm_memfrag` did not link (`ld: unknown options: --wrap=pthread_mutex_unlock`). On macOS the test now defines `pthread_mutex_unlock`
  itself and passes the call on to the system's. ELF builds keep `--wrap`.
