# `libdispatch` Clean-Room Compile Probe (`arm64`, `-O2`)

SPDX-License-Identifier: GPL-3.0-only

Compiles Apache-2.0 `darlinghq/darling-libdispatch` (`820e37e0e7937d8649e384bf5804f34365ae3646`)
core C/C++ sources to real arm64 `.o` objects at Release `-O2` with `-nostdinc -nostdinc++`,
zero `.sdk/` header leaks, and zero patches to upstream `darling-libdispatch`.

## Files

- `config/config_ac.h`: clean-room autoconf header consumed by `src/internal.h` via
  `__has_include(<config/config_ac.h>)`. Disables Objective-C, Firehose, DTrace, Mach
  vouchers, and platform workqueues; enables `DISPATCH_USE_INTERNAL_WORKQUEUE=1` and
  `USE_MACH_SEM=1` (`USE_POSIX_SEM=0`). Defines arm64 `_COMM_PAGE_START_ADDRESS` (`0x0000000fffffc000ULL`)
  and `_COMM_PAGE_CPU_QUIESCENT_COUNTER` (`+ 0x180ULL`, compile-time only; never
  dereferenced until mapped or disabled for runtime).
- `dispatch/private.h`: 1-line forwarder to `darling-libdispatch`'s own `private/private.h`.
- `objc/objc.h`: minimal clean-room `Class`/`id`/`SEL`/`IMP`/`BOOL` typedefs for `USE_OBJC=0`.
- `os/atomic_private.h`: minimal clean-room wrapper over C11 `<stdatomic.h>` required by
  `-DDARLING` (`src/object_internal.h:32`).
- `os/object_private.h`: undefines `DARLING` around `#include_next <os/object_private.h>` so
  upstream `os/object_private.h:81` does not force `OS_OBJECT_HAVE_OBJC2=1` when `USE_OBJC=0`,
  then restores `#define DARLING 1`.
- `pthread.h`: C++ overload shim (`pthread_mach_thread_np(uintptr_t)`) over `#include_next <pthread.h>`
  for upstream `src/shims/tsd.h:332` in `src/block.cpp`.
- `limits.h`, `stdio.h`, `stdlib.h`, `syslog.h`: `#include_next` wrappers adding `PATH_MAX` (1024),
  `dprintf`, `getprogname`, and `vsyslog` for `src/init.c` (kept inside `libdispatch/`).
- `mig_defs/mach/{std_types,mach_types}.defs`: minimal clean-room MIG wire types
  for build-time `migcom` generation of `protocol.{h,User.c}` and
  `protocolServer.{h,c}` from upstream `src/protocol.defs` (zero checked-in
  generated files).
- `compile_probe.sh`: generates the 4 MIG files at build time with `-nostdinc`,
  builds 20 core sources plus `protocolUser.c` and `protocolServer.c` at `-O2`,
  enforces anchored `-MD` zero-`.sdk/` / allowed-tree checks (including MIG
  preprocessing deps), asserts `ok >= 20` and `mok == 2`, diffs `nm -u` against
  `libSystem.tbd` + `libc++abi.dylib` + `libc++.1.dylib`, and runs a mutation
  probe removing `config/config_ac.h` (expects 0/20 compiled).

Note on flags: `-DDARLING` unlocks upstream's own `dispatch_pthread_root_queue_observer_hooks_s`
ordering in `src/queue_internal.h:460`; `-Wno-int-conversion` works around Clang 17 rejecting
upstream `src/shims/tsd.h:332` passing `(uintptr_t)pthread_self()` (via line 321 macro) to
`pthread_mach_thread_np` in C (C++ uses the `pthread.h` overload shim above).

## Results (`compile_probe.sh`, Release `-O2`, zero `.sdk/` leaks)

- **Compiled cleanly: 20/20 core sources + 2/2 generated MIG stubs = 22 objects**
  (`475` defined symbols incl. all `22` `*vtable*` symbols, `371` undefined total:
  `237` resolved internally, `52` resolved by the `1100` `libSystem`/`libc++abi`/`libc++.1`
  exports, `82` remaining in `missing_syms.txt`):
  - `OK` core (20): `src/allocator.c`, `src/apply.c`, `src/benchmark.c`, `src/block.cpp`,
    `src/data.c`, `src/event/event.c`, `src/event/event_kevent.c`, `src/event/workqueue.c`,
    `src/init.c`, `src/io.c`, `src/object.c`, `src/once.c`, `src/queue.c`, `src/semaphore.c`,
    `src/shims.c`, `src/shims/lock.c`, `src/shims/yield.c`, `src/source.c`, `src/time.c`,
    `src/transform.c`.
  - `OK` MIG (2): `mig/protocolUser.c`, `mig/protocolServer.c`.
  - Remaining `FAIL`: none (`0/20`).
- **Remaining 82 symbols in `missing_syms.txt`**:
  - Intra-`libdispatch` outside the 20 core `SRCS` (23):
    - `src/mach.c` (16): `__dispatch_mach_activate`, `__dispatch_mach_barrier_invoke`,
      `__dispatch_mach_debug`, `__dispatch_mach_dispose`, `__dispatch_mach_invoke`,
      `__dispatch_mach_ipc_handoff_invoke`, `__dispatch_mach_merge_msg`,
      `__dispatch_mach_msg_async_reply_invoke`, `__dispatch_mach_msg_debug`,
      `__dispatch_mach_msg_dispose`, `__dispatch_mach_msg_invoke`,
      `__dispatch_mach_notification_merge_evt`, `__dispatch_mach_reply_merge_msg`,
      `__dispatch_mach_send_barrier_drain_invoke`, `__dispatch_mach_wakeup`,
      `__dispatch_xpc_sigterm_merge_evt`.
    - `src/voucher.c` (6): `__voucher_activity_debug_channel_init`, `__voucher_atfork_child`,
      `__voucher_init`, `__voucher_thread_cleanup`, `_voucher_release`, `_voucher_retain`.
    - `src/workgroup.c` (1): `__os_workgroup_tsd_cleanup`.
  - `non_dispatch` (59; `57` true externals + `2` `tsd.h` keys lacking upstream definition):
    - Undeclared-definition TSD keys (`src/shims/tsd.h:193-194`, `!DISPATCH_USE_DIRECT_TSD`) (2):
      `_dispatch_priority_key`, `_dispatch_r2k_key`.
    - Blocks runtime (6): `__Block_copy`, `__Block_object_assign`, `__Block_object_dispose`,
      `__Block_release`, `__NSConcreteGlobalBlock`, `__NSConcreteStackBlock`.
    - Compiler runtime (1): `___udivti3`.
    - `libSystem` / Mach / ulock / pthread / POSIX (50): `_NDR_record`, `___ulock_wait`,
      `___ulock_wake`, `__pthread_workloop_destroy`, `_clock_gettime_nsec_np`, `_dprintf`,
      `_getprogname`, `_guarded_close_np`, `_guarded_kqueue_np`, `_guarded_open_np`,
      `_host_get_special_port`, `_host_request_notification`, `_kevent_qos`,
      `_mach_absolute_time`, `_mach_continuous_time`, `_mach_error_string`,
      `_mach_get_times`, `_mach_make_memory_entry_64`, `_mach_msg_destroy`,
      `_mach_port_request_notification`, `_mach_timebase_info`, `_mach_vm_allocate`,
      `_mach_vm_deallocate`, `_mach_vm_map`, `_madvise`, `_malloc_engaged_nano`,
      `_posix_memalign`, `_pthread_attr_getschedparam`, `_pthread_attr_getschedpolicy`,
      `_pthread_attr_setschedparam`, `_pthread_get_stackaddr_np`,
      `_pthread_qos_max_parallelism`, `_pthread_setschedparam`, `_pthread_sigmask`,
      `_rand`, `_semaphore_create`, `_semaphore_destroy`, `_semaphore_signal`,
      `_semaphore_timedwait`, `_semaphore_wait`, `_sigdelset`, `_sigfillset`, `_sigsuspend`,
      `_sleep`, `_sysctl`, `_sysctlbyname`, `_syslog`, `_thread_switch`, `_vm_page_size`,
      `_vsyslog`.

## Reproducing

```sh
EXT=build-macos/userland-probe/ext \
    CXX_OUT=build-macos/cxx/out CXX_EXT=build-macos/dyld/ext \
    src/startup/mldr/macos/libdispatch/compile_probe.sh
```
