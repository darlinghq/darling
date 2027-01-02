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

`darling_ppc.cpp` syntax-checked cleanly (`-std=c++23 -Wall -Wextra -fsyntax-only`, 0 warnings in modified files; not compiled, linked, or runtime-tested on macOS) against local `dolphin-ppc` headers; `emu_ppc_backend.h` syntax-checked cleanly as C11 (`-Wall -Wextra -Werror`). Note: other `tests/ppc-cfm/` files on `origin/master` (`check_pkg3.c`, `check_m68k_call.c`, `check_m68k_imports.c`, `pefrun.c`) still use Linux-only `MAP_FIXED_NOREPLACE` (out of scope here).
