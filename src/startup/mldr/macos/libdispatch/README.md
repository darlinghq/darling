# `libdispatch` Private arm64 Dylib & Clean-Room Compile Probe (`-O2`)

SPDX-License-Identifier: GPL-3.0-only

Builds and tests a real arm64 `libdispatch.dylib` at Release `-O2` from pinned Apache-2.0
`darlinghq/darling-libdispatch` (`820e37e0e7937d8649e384bf5804f34365ae3646`, never vendored,
zero upstream patches) against clean-room headers and our private `libSystem.B.dylib`
(`301` exports, zero `.sdk/` leaks).

## Files

- `config/config_ac.h`: clean-room autoconf header (`USE_OBJC=0`, `USE_MACH_SEM=1`,
  `VOUCHER_USE_MACH_VOUCHER=0`, `DISPATCH_USE_INTERNAL_WORKQUEUE=1`, `HAVE_MACH=1`,
  `HAVE_MACH_APPROXIMATE_TIME=0`, `HAVE_SYS_GUARDED_H=1`).
- Clean-room `#include_next` wrappers (6):
  - `os/object_private.h`: hides `-DDARLING` only while reading upstream `os/object_private.h`
    so `OS_OBJECT_HAVE_OBJC2=0` and pure C vtables are selected.
  - `pthread.h`: C++ inline overload for `pthread_mach_thread_np(uintptr_t)`.
  - `limits.h`: defines POSIX `PATH_MAX` (`1024`).
  - `stdio.h`: declares `dprintf` (exported by `libSystem.B.dylib`).
  - `stdlib.h`: declares `getprogname` (exported by `libSystem.B.dylib`).
  - `syslog.h`: declares `vsyslog` (exported by `libSystem.B.dylib`).
- `dispatch/private.h`, `objc/objc.h`, `os/atomic_private.h`: minimal clean-room headers for
  `USE_OBJC=0` and `-DDARLING`.
- `mig_defs/mach/{std_types,mach_types}.defs`: minimal clean-room MIG wire types for build-time
  `migcom` generation of `protocol.{h,User.c}` and `protocolServer.{h,c}` from `src/protocol.defs`.
- `glue.c`: `dispatch_priority_key`, `dispatch_r2k_key` (declared in `src/shims/tsd.h:193-194`
  but omitted from `src/init.c`), `_os_workgroup_tsd_cleanup` no-op stub, and clean-room `__udivti3`.
- `mach_stub.c`: 16 stubs for uncompiled `src/mach.c` (15 `_dispatch_mach_*` +
  `_dispatch_xpc_sigterm_merge_evt`) and 7 `__attribute__((visibility("hidden")))` Mach-API
  fallbacks not yet exported by private `libSystem.B.dylib` (`host_get_special_port`,
  `host_request_notification`, `mach_port_request_notification`, `mach_msg_destroy`,
  `mach_make_memory_entry_64`, `mach_vm_allocate`, `mach_vm_deallocate`; the last two delegate
  to `libSystem`'s real `vm_allocate`/`vm_deallocate`).
- `build.sh`: compiles 20/20 core sources + `src/voucher.c` (`VOUCHER_USE_MACH_VOUCHER=0`) +
  `src/BlocksRuntime/{runtime.c,data.c}` (Apache-2.0 with Runtime Library Exception) +
  2 generated MIG stubs + `glue.c` + `mach_stub.c` at Release `-O2`, with `DISPATCH_ALLOCATOR=0`
  and `USE_LIBDISPATCH_INIT_CONSTRUCTOR=1`, filters `xcodeconfig/libdispatch.aliases` to defined
  symbols, enforces anchored `-MD` zero-`.sdk/` checks, and verifies `nm -u` resolves 100% against
  private `libSystem.tbd`.
- `compile_probe.sh`: compiles 20/20 core sources + 2/2 MIG stubs at `-O2`, checks zero `.sdk/`
  leaks, reports `missing_external` vs `libSystem.tbd` + `libc++abi` + `libc++.1`, and runs the
  `config/config_ac.h` removal mutation probe (`SUMMARY: ok=0 fail=20 total=20`).

## Why `HAVE_MACH=1` + `DISPATCH_ALLOCATOR=0`

Upstream `src/queue.c:7269` contains `#error "runloop support not implemented on this platform"`
when `TARGET_OS_MAC=1` and `HAVE_MACH=0`, and `src/shims/mach.h` typedefs collide with our
`mach/` headers. Using `HAVE_MACH=1` with `DISPATCH_ALLOCATOR=0` (avoiding `mach_vm_map`) and
`mach_stub.c` compiles 20/20 core sources with zero upstream patches and zero edits to
`libSystem.B.dylib`.

## Known gap (`libSystem` / `src/mach.c`)

- `src/startup/mldr/macos/libsystem/libsystem_mach.c:63`: `mach_absolute_time()` currently returns
  raw `cntvct_el0` instead of sleep-offset-adjusted uptime ticks (`CLOCK_UPTIME_RAW`). As a result,
  `EVFILT_TIMER` with `NOTE_ABSOLUTE | NOTE_MACHTIME` (`dispatch_time(DISPATCH_TIME_NOW, ...)`)
  schedules `host_sleep_time` in the future. `dispatch_walltime` uses
  `NOTE_NSECONDS | NOTE_MACH_CONTINUOUS_TIME` (`mach_continuous_time()` matches `cntvct_el0`) and
  fires normally.
- Remaining unimplemented `src/mach.c` / `libSystem` symbols for full `HAVE_MACH=1` without
  `mach_stub.c`: the 16 `src/mach.c` symbols and 7 Mach APIs listed above, plus `mach_vm_map` if
  `DISPATCH_ALLOCATOR=1` is re-enabled.
- `compile_probe.sh` (`22` objects, `475` defined, `371` undefined total, `40` missing external
  before `src/voucher.c`, `BlocksRuntime`, `glue.c`, and `mach_stub.c`).
- `build.sh` (`94` imports, `539` exports, `0` hidden Mach fallbacks or `___udivti3` exported, `nm -u` 100%
  satisfied by `libSystem.B.dylib`'s `301` exports).
