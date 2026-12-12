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
- Not exercised yet: the Darling dylib arena, maxprot, mseal and arm64e dlsym code (they compile, no guest loads a dylib).
- A missing dependency still falls through to the raw host path and to the Cryptex path (`dyld2.cpp:4399-4416`): patch pending.
- `fetch.sh` re-runs compare only `HEAD` with the pin.
