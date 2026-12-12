# Guest dyld: known issues

- **No real locking (needed before a threaded guest runs).** `rt/rt_libc.c` `pthread_mutex_lock/unlock` do not lock, so dyld's global
  dlopen lock (`dyldLock.cpp:49,56`) protects nothing. They only stop the process (exit 70) if a second thread
  enters while the lock is held. The check is best-effort, not atomic: two threads can race past it. Real locks must come from
  libSystem's helper table before a threaded guest runs.
- Exceptions and the C++ runtime are built single-threaded (`_LIBCXXABI_HAS_NO_THREADS`, `_LIBUNWIND_HAS_NO_THREADS`):
  one global exception state, safe only under the dyld lock above.
- `mach_msg` and `mach_msg_overwrite` always fail (`rt/rt_mach.c`): no observer notification yet.
- `DYLD_PRINT_STATISTICS` prints meaningless times (cause not investigated).
- A missing inserted library is reported twice by dyld (two load attempts); not investigated.
- Exercised now (stage 2): the Darling dylib arena (dylibs land at 0x300000000). Not exercised: maxprot, mseal and arm64e dlsym.
- `fetch.sh` re-runs compare only `HEAD` with the pin.

## Stage 2 (dependencies from a private root)

- **Root semantics are stricter than stock dyld's.** With `--root DIR` dyld opens only paths under DIR (checked on the path string
  before the stat and again on the path the descriptor really has after open, so symlinks and `..` cannot leave). Relative and
  leaf install names (`libx.dylib`, `./libx.dylib`) are refused, because stock dyld would resolve them against the host's
  current directory and `/usr/lib`; a `DYLD_FALLBACK_LIBRARY_PATH` inside the root still finds a leaf name. An absolute `-rpath`
  entry is not re-rooted (stock dyld does not either): `@rpath` works through entries that already lie under the root, such as
  `@executable_path/lib`. The guest program must sit under the root for `@executable_path` and `@loader_path` to resolve.
- The root must be canonical for dyld's string compare: the launcher canonicalises `--root` itself (`F_GETPATH`).
  `DYLD_ROOT_PATH=/` would switch confinement off, so the launcher refuses a root of `/` and a colon list.
- The host's `DYLD_INSERT_LIBRARIES` is applied to the launcher process itself by the host dyld before `main`; the launcher
  only keeps it from the guest. Run the launcher without it.
- **Lazy binding is not supported (next stage).** Guests must link with `-bind_at_load` (or use chained fixups, which work). Our
  libSystem's `dyld_stub_binder` is a `brk #0`: a lazily bound call ends the guest with SIGTRAP (status 133) and no message.
- **No libdyld handshake yet.** libSystem registers no `LibSystemHelpers` (`dyldLibSystemInterface.h` versions 1 to 13: dyld lock,
  `malloc`/`free`, `cxa_atexit`, `pthread_key_*`, `startGlueToCallExit`, `isLaunchdOwned`, `vm_alloc`, `mmap`,
  `cxa_finalize_ranges`) and has no `_dyld_func_lookup`, so dyld never learns that libSystem is initialised
  (`libSystemInitialized` stays false), terminators are not registered, `dlopen`/`dlsym`/`_dyld_*` do not exist for guests, and
  main's return goes through our own exit glue (`rt_start_glue_exit`). Any image with an initializer (a `constructor` function, a C++ static) is refused: dyld stops with "initializer in image (...) that does not link with libSystem.dylib" (status 134), because libSystem never sets `libSystemInitialized`.
- The test dylibs link a link-time copy of the libSystem stub that also names `dyld_stub_binder` (ld64 insists for dylibs).
- Closure mode: never on without an internal install; `GUEST_DYLD_USE_CLOSURES=1` changes nothing (tested). The shared cache is
  never mapped (`#ifndef DARLING` around `mapSharedCache`, `__shared_region_check_np` fails).
- x86_64, i386 and ppc guests still use the in-launcher binder; this dyld is arm64 only.
- A symlink or `..` that starts under the root and leaves it is opened before the post-open check refuses it (never mapped). Such a link to a FIFO or device would block that open; paths that do not start under the root are refused before any open.
- `DYLD_PRINT_TO_FILE` writes where its value says, outside the root. The value comes from the invoker's `GUEST_DYLD_*` variables, not from guest code.
- `deps_regions.py` accepts any executable region in the host shared-cache range (0x180000000 to 0x300000000) without comparing content: a host dylib mapped there would pass. dyld maps guest dylibs at 0x300000000 and above, so the realistic leak is checked.
- dyld halts if `DYLD_ROOT_PATH` is `/` or holds a non-absolute entry; stock dyld ignores such a root, which here would mean loading from the host.
