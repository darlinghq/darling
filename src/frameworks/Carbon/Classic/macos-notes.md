# Classic and CFM Host Tests on macOS arm64

## Why low-4 GiB tests skip on macOS arm64

On macOS arm64, Mach-O executables use a 4 GiB `__PAGEZERO` (`0x0..0x1_0000_0000`). Linking an arm64 binary with `-Wl,-pagezero_size,0x4000` is `SIGKILL`ed by XNU at `exec` (exit 137). As a result, `mmap` hints below 4 GiB (`0x10000000`, `0x30000000`, `0x50000000`, `0x70000000`) fail or land above `UINT32_MAX`, and `cfm_host_posix.c` rejects them (`cfm_posix_guest_address` requires `host == guest <= UINT32_MAX`).

`cfm_host_posix`, `cfm_file`, `cfm_rm_real`, `cfm_main`, and `cfm_m68k_launch` probe a low-4 GiB mapping at startup and exit 77 (`SKIP: no low addresses to map the guest at`) when the host refuses one, leaving Linux behavior unchanged.

## Guest-base offset design summary

Running `cfm_posix` and the Classic 68k/PEF layers natively on macOS arm64 requires decoupling guest 32-bit addresses from host 64-bit pointers:

1. Reserve a `PROT_NONE` window at an OS-chosen `uintptr_t guest_base` (mirroring `src/startup/mldr-macos/emu/ppc/darwin_ppc.cpp` and `ppc_host.c`), keeping `guest_base == 0` on 32-bit Linux ppc guests.
2. Back `host->map` / `host->unmap` with `MAP_FIXED` allocations inside `[guest_base, guest_base + window_size)` and restore unmapped ranges to `PROT_NONE`.
3. Translate between 32-bit guest addresses and host pointers via `guest_base` offsets (`guest_to_host` / `host_to_guest`) instead of casting `uintptr_t` to `uint32_t`, and route `cfm_gate_dispatch` and `dlsym` targets through host-side thunks rather than encoding 64-bit host addresses into 32-bit PPC code.
4. Replace `/proc/self/maps` permission checks in `check_host_posix.c` and `check_file.c` with `mach_vm_region` on `APPLE`.

Acceptance criteria for the follow-up implementation: all five skipped low-4 GiB tests pass on macOS arm64 without `SKIP` (77).
