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
- `mig_defs/mach/{std_types,mach_types}.defs`: minimal clean-room MIG wire types
  for build-time `migcom` generation of `protocol.{h,User.c}` and
  `protocolServer.{h,c}` from upstream `src/protocol.defs` (zero checked-in
  generated files).
- `compile_probe.sh`: generates the 4 MIG files at build time with `-nostdinc`,
  builds 20 core sources plus `protocolUser.c` and `protocolServer.c` at `-O2`,
  enforces anchored `-MD` zero-`.sdk/` / allowed-tree checks (including MIG
  preprocessing deps), asserts `ok >= 14` and `mok == 2`, diffs `nm -u` against
  `libSystem.tbd` + `libc++abi.dylib` + `libc++.1.dylib`, and runs a mutation
  probe removing `config/config_ac.h` (expects 0/20 compiled).

Note on flags: `-DDARLING` unlocks upstream's own `dispatch_pthread_root_queue_observer_hooks_s`
ordering in `src/queue_internal.h:460`; `-Wno-int-conversion` works around Clang 17 rejecting
upstream `src/shims/tsd.h:332` passing `(uintptr_t)pthread_self()` (via line 321 macro) to `pthread_mach_thread_np`.

## Results (`compile_probe.sh`, Release `-O2`, zero `.sdk/` leaks)

- **Compiled cleanly: 14/20 core sources + 2/2 generated MIG stubs = 16 objects**
  (`159` defined symbols, `189` undefined total, `117` missing after subtracting
  the `1100` `libSystem`/`libc++abi`/`libc++.1` exports):
  - `OK` core (14): `src/allocator.c`, `src/apply.c`, `src/benchmark.c`, `src/event/event.c`,
    `src/event/workqueue.c`, `src/io.c`, `src/once.c`, `src/semaphore.c`, `src/shims.c`,
    `src/shims/lock.c`, `src/shims/yield.c`, `src/source.c`, `src/time.c`, `src/transform.c`.
  - `OK` MIG (2): `mig/protocolUser.c`, `mig/protocolServer.c`.
  - Remaining `FAIL` (6, first error shown; all 3 former `protocol*.h` failures
    now clear MIG headers): `src/block.cpp` (C++ `pthread_mach_thread_np(uintptr_t)`),
    `src/data.c` & `src/object.c` (ObjC vtable macros), `src/event/event_kevent.c`
    (`NOTE_NSECONDS`), `src/init.c` (ObjC vtable `_os_obj_xref_dispose`),
    `src/queue.c` (`TAILQ_CONCAT`).
- **True external symbol gap across the 16 compiled objects: 26 symbols** (the other
  91 of 117 are intra-`libdispatch` references, including 6 `__OS_dispatch_*_vtable`
  symbols):
  - Blocks runtime (4): `__Block_object_assign`, `__Block_object_dispose`,
    `__Block_release`, `__NSConcreteStackBlock`.
  - Compiler runtime (1): `___udivti3`.
  - `libSystem` / Mach / ulock / pthread (21): `_NDR_record`, `___ulock_wait`,
    `___ulock_wake`, `_clock_gettime_nsec_np`, `_mach_absolute_time`,
    `_mach_continuous_time`, `_mach_get_times`, `_mach_msg_destroy`,
    `_mach_timebase_info`, `_mach_vm_map`, `_madvise`, `_malloc_engaged_nano`,
    `_posix_memalign`, `_pthread_qos_max_parallelism`, `_semaphore_create`,
    `_semaphore_destroy`, `_semaphore_signal`, `_semaphore_timedwait`,
    `_semaphore_wait`, `_thread_switch`, `_vm_page_size`.

## Reproducing

```sh
EXT=build-macos/userland-probe/ext \
    CXX_OUT=build-macos/cxx/out CXX_EXT=build-macos/dyld/ext \
    src/startup/mldr/macos/libdispatch/compile_probe.sh
```
