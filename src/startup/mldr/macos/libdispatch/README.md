# `libdispatch` Private arm64 Dylib & Clean-Room Compile Probe (`-O2`)

SPDX-License-Identifier: GPL-3.0-only

Builds and tests a real arm64 `libdispatch.dylib` at Release `-O2` from pinned Apache-2.0
`darlinghq/darling-libdispatch` (`820e37e0e7937d8649e384bf5804f34365ae3646`, never vendored,
zero upstream patches) against clean-room headers and our private `libSystem.B.dylib`
(`316` exports, zero `.sdk/` leaks).

## Files

- `config/config_ac.h`: clean-room autoconf header (`USE_OBJC=0`, `USE_MACH_SEM=1`,
  `VOUCHER_USE_MACH_VOUCHER=0`, `DISPATCH_USE_INTERNAL_WORKQUEUE=1`, `HAVE_MACH=1`,
  `HAVE_MACH_APPROXIMATE_TIME=0`, `HAVE_SYS_GUARDED_H=1`).
- Clean-room `#include_next` wrappers (6):
  - `os/object_private.h`: hides `-DDARLING` only while reading upstream `os/object_private.h`
    so `OS_OBJECT_HAVE_OBJC2=0` and pure C vtables are selected.
  - `pthread.h`: C++ inline overload for `pthread_mach_thread_np(uintptr_t)`, plus
    `__TSD_MACH_SPECIAL_REPLY` routed to `_dispatch_mach_special_reply_key()`.
  - `limits.h`: defines POSIX `PATH_MAX` (`1024`).
  - `stdio.h`: declares `dprintf` (exported by `libSystem.B.dylib`).
  - `stdlib.h`: declares `getprogname` (exported by `libSystem.B.dylib`).
  - `syslog.h`: declares `vsyslog` (exported by `libSystem.B.dylib`).
- `dispatch/private.h`, `objc/objc.h`, `os/atomic_private.h`: minimal clean-room headers for
  `USE_OBJC=0` and `-DDARLING`.
- `mig_defs/mach/{std_types,mach_types}.defs`: minimal clean-room MIG wire types for build-time
  `migcom` generation of `protocol.{h,User.c}` and `protocolServer.{h,c}` from `src/protocol.defs`.
- `glue.c`: `dispatch_priority_key`, `dispatch_r2k_key` (declared in `src/shims/tsd.h:193-194`
  but omitted from `src/init.c`), hidden `_dispatch_mach_special_reply_key()` (lazy `pthread_once`
  + `pthread_key_create` for `__TSD_MACH_SPECIAL_REPLY`), `_os_workgroup_tsd_cleanup` no-op stub,
  and clean-room `__udivti3`.
- `build.sh`: compiles 20/20 core sources + `src/mach.c` (when `HAVE_MACH=1`, replacing the former
  `mach_stub.c`) + `src/voucher.c` (`VOUCHER_USE_MACH_VOUCHER=0`) +
  `src/BlocksRuntime/{runtime.c,data.c}` (Apache-2.0 with Runtime Library Exception) +
  2 generated MIG stubs + `glue.c` at Release `-O2`, with `DISPATCH_ALLOCATOR=0`
  and `USE_LIBDISPATCH_INIT_CONSTRUCTOR=1`, filters `xcodeconfig/libdispatch.aliases` to defined
  symbols, enforces anchored `-MD` zero-`.sdk/` checks, asserts zero leaked hidden exports,
  and verifies `nm -u` resolves 100% against private `libSystem.tbd`.
- `compile_probe.sh`: compiles 20/20 core sources + 2/2 MIG stubs at `-O2`, checks zero `.sdk/`
  leaks, reports `missing_external` vs `libSystem.tbd` + `libc++abi` + `libc++.1`, and runs the
  `config/config_ac.h` removal mutation probe (`SUMMARY: ok=0 fail=20 total=20`).

## Why `HAVE_MACH=1` + `DISPATCH_ALLOCATOR=0`

Upstream `src/queue.c:7269` contains `#error "runloop support not implemented on this platform"`
when `TARGET_OS_MAC=1` and `HAVE_MACH=0`, and `src/shims/mach.h` typedefs collide with our
`mach/` headers. Using `HAVE_MACH=1` with `DISPATCH_ALLOCATOR=0` (avoiding `mach_vm_map`)
compiles all 20 core sources plus `src/mach.c` with zero upstream patches.

## Status (`libSystem` / `src/mach.c`)

- Resolved: `mach_absolute_time()` (`src/startup/mldr/macos/libsystem/libsystem_mach.c`) uses
  Mach trap `-3` (`MACH_N_ABSOLUTE_TIME`) to return sleep-adjusted uptime ticks matching the host,
  so both `dispatch_time(DISPATCH_TIME_NOW, ...)` (`NOTE_ABSOLUTE | NOTE_MACHTIME`) and
  `dispatch_walltime` (`NOTE_NSECONDS | NOTE_MACH_CONTINUOUS_TIME`) timers fire normally.
- Resolved: `src/mach.c` compiles and links cleanly into `libdispatch.dylib`, removing all 16
  stubs from `mach_stub.c`. Private `libSystem.B.dylib` exports `thread_get_special_reply_port`
  (raw Mach trap `-50`) and `thread_destruct_special_reply_port` (wrapper over `mach_port_destruct`
  and `mach_port_deallocate`).
- `mach_vm_map` and `mach_vm_remap` are now exported by the private `libSystem.B.dylib` (MIG 4811 and 4813).
- `compile_probe.sh` (`22` objects, `475` defined, `371` undefined total, `40` missing external
  before `src/mach.c`, `src/voucher.c`, `BlocksRuntime`, and `glue.c`).
- `build.sh` (`104` imports, `569` exports, `0` hidden Mach fallbacks or `___udivti3` /
  `__dispatch_mach_special_reply_key` exported, `nm -u` 100% satisfied by `libSystem.B.dylib`'s
  `316` exports).
