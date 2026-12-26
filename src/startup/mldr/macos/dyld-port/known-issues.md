# Guest dyld: known issues

- **`rt/rt_libc.c` mutexes do not lock** (APSL file, unchanged): they only stop the process (exit 70) if a second thread enters while the lock is held. Since stage 6 no guest path reaches them: dyld takes its global lock through libSystem's helper table (see Stage 6, below).
- Exceptions and the C++ runtime are built single-threaded (`_LIBCXXABI_HAS_NO_THREADS`, `_LIBUNWIND_HAS_NO_THREADS`):
  one global exception state, safe only while dyld's own throws happen under the dyld lock; dlopen drops that lock before initialisers, as dyld does (stage 6, below).
- `mach_msg` and in-place `mach_msg_overwrite` (`!rm || rm == m`) run via trap -47 in `rt/rt_mach.c`; distinct `rm != m` still returns `KR_NOT_SUPPORTED` (46), and no observer notification is wired yet.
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
- Closure mode: never on without an internal install; `GUEST_DYLD_USE_CLOSURES=1` changes nothing (tested). The shared cache is
  never mapped (`#ifndef DARLING` around `mapSharedCache`, `__shared_region_check_np` fails).
- x86_64, i386 and ppc guests still use the in-launcher binder; this dyld is arm64 only.
- A symlink or `..` that starts under the root and leaves it is opened before the post-open check refuses it (never mapped). Such a link to a FIFO or device would block that open; paths that do not start under the root are refused before any open.
- `DYLD_PRINT_TO_FILE` writes where its value says, outside the root. The value comes from the invoker's `GUEST_DYLD_*` variables, not from guest code.
- `deps_regions.py` accepts any executable region in the host shared-cache range (0x180000000 to 0x300000000) without comparing content: a host dylib mapped there would pass. dyld maps guest dylibs at 0x300000000 and above, so the realistic leak is checked.
- dyld halts if `DYLD_ROOT_PATH` is `/` or holds a non-absolute entry; stock dyld ignores such a root, which here would mean loading from the host.

## Stage 3 (lazy binding and the libdyld handshake)

- **Stage 3 (lazy binding and the handshake) works for the cases in `lazy.sh`.** `dyld_stub_binder` binds through dyld's fast stub
  entry, libSystem registers a version 13 helper table from an `__init_offsets` initializer, and initializers and exit handlers run
  (libSystem's `exit`, `atexit`, `__cxa_atexit`, `__cxa_finalize`). Remaining gaps below.
- **Single-threaded libSystem (stage 3 text, fixed in stage 6).** The helper table now holds real locks, keys, and a per-thread dlerror buffer, and the launcher's thread service starts threads; see Stage 6, below.
- **malloc**: see Stage 4 (it is now a size-class heap that guests import; this stage's bump-and-free-list heap is gone).
- **Helper entries no dyld-driven test reaches**: `malloc`, `free`, `malloc_size` (dyld uses the pool until libSystem is up and the tests
  never grow it), `cxa_finalize` and `cxa_finalize_ranges` (only `dlclose` calls them), `vm_alloc`, `mmap`, the dlerror helpers,
  the pthread key helpers and `isLaunchdOwned`. `lazy_unit.c` calls each through the table on the host, so their code runs, but dyld
  itself had not been seen calling them when this was written (stage 3); stage 5 adds `dlopen`/`dlclose` but did not trace which entries they use.
- The libSystem initializer writes a message to fd 2 and exits 70 or 71 if dyld's lookup fails; it cannot be reached under dyld
  (the `__dyld` slot is filled before any initializer runs), so that path is untested.
- **Main's return goes through `exit` in libSystem** (`startGlueToCallExit`); a guest linked without libSystem still uses `rt_start_glue_exit`.
- **libSystem links with SDK version 10.13 on purpose**: dyld refuses the `__dyld` section of any other dylib built against SDK 10.14
  or later. The slot is what lets libSystem call `_dyld_func_lookup`; a split into a separate `/usr/lib/system/libdyld.dylib`
  would avoid the old version, at the cost of a second dylib and a re-export.
- **`dlopen`/`dlsym`/`dlerror` and the `_dyld_*` APIs**: see Stage 5 (libSystem forwards to the entry points dyld publishes). The dlerror helpers are now exercised by dyld itself (the golden texts in `dl.sh`); which of the other helper entries listed above dlopen and dlclose reach was not traced.
- **Thread-local variables**: see Stage 5.
- **Program variables**: see Stage 4 (`environ`, `getenv`, `__progname`, `_NSGet*` now come from the initialiser's arguments; the `__dyld` section
  is still 16 bytes, so dyld takes no `ProgramVars` from it).

## Stage 4 (a C library in the private libSystem)

What exists: musl v1.2.5 (MIT, fetched at a pin, `libsystem/libc/`) with our platform layer: string, stdlib (strtol family, strtod, qsort,
bsearch, atoi...), ctype, stdio (printf family including `%e %f %g`, FILE over read/write, fopen, getline, setvbuf) and getenv; our size-class
`malloc`/`free`/`realloc`/`calloc`/`malloc_size`; `environ`, `_NSGetArgv/_NSGetArgc/_NSGetEnviron/_NSGetProgname/_NSGetExecutablePath`,
`__progname`; `abort`, `isatty`, `setjmp/longjmp` (arm64 asm), `___stack_chk_guard/___stack_chk_fail`, `___chkstk_darwin`. 182 exports, no
rebase or bind opcodes (the in-launcher mapper still loads it). `run.sh` runs `libc.sh` last: programs built against OUR headers
(`libsystem/libc/include`, no platform SDK) and our libSystem run under the ported dyld, and the same sources built with the host compiler
defaults and the host libSystem are the D0 reference (stdout, stderr and exit status equal).

- **Headers are an open question.** Our headers declare what the library exports and are not the platform's. A third-party program is compiled
  against the platform's headers, which define inline helpers and rename some functions at link time; the symbols those references need are not known
  here (the SDK headers are deliberately not read by this build) and the guests run so far use none. Two routes, undecided: a header set written to be
  ABI-compatible with the platform's (struct layouts, macros, renames), or exports for whatever internal symbols the platform's headers reach, found by
  linking real programs and reading the linker's undefined-symbol list. Either way `FILE`, `errno`, the ctype macros and `stdout` must then agree between header and library.
- **Single-threaded (stage 4 text, fixed in stage 6).** FILE locks, `__lock`, the heap, `errno` and `pthread` are thread-aware now; see Stage 6, below. setjmp has no thread state.
- **Floating point**: printf and strtod work (musl's, with `long double` = double as on arm64 Darwin); `math.h` is not exported (only the few helpers
  printf needs, unexported). `%a` is musl's format. `printf("%Lf")` takes a 64-bit long double like the platform's.
- **Locale and wide characters**: C locale only, `MB_CUR_MAX` is 4 (UTF-8), `setlocale`, `wchar` functions, `iconv`, and `wprintf` are absent; `isalpha(200)` is 0. `strerror` covers errno 0 to 107 in our own wording, with the conventional phrase kept for 27 of them (`glue/strerror.c`, `libc/strerror_kept.tsv`); the other texts differ from the platform's by design (`strerror(0)` is "No error"). The unknown-number buffer of `strerror` is static and not thread-safe; `strerror_r` (XSI form) is thread-safe.
- **stdio buffering**: musl's policy: stdout is line buffered only when `isatty(1)` at startup, otherwise fully buffered (1024 bytes, `BUFSIZ`), stderr unbuffered, stdin
  buffered; `exit` flushes after the `atexit` handlers, `_exit` and `abort` do not (same as the platform). `fflush(NULL)` walks only streams opened with `fopen`/`fdopen` plus the three standard streams.
- **malloc (one lock for the whole heap since stage 6) never coalesces or splits and never returns small blocks to the system**: a freed block goes back to its size class (quarter-octave
  classes up to 128 KiB), blocks over 128 KiB are mapped and unmapped directly. Fragmentation across classes is possible. `free` of a block that is already free or of a
  pointer malloc did not return aborts with a message; there is no `aligned_alloc`, `memalign`, `valloc`, `reallocf` or `malloc_zone_*`.
  `realloc(p, 0)` returns a minimum block and frees `p` (the platform's behaviour).
- **No signals**: `abort` is `kill(getpid(), SIGABRT)` then `_exit(134)`; `setjmp` does not save the signal mask (`sigsetjmp` is the same code).
  `__stack_chk_fail` writes a line and aborts.
- **Not exported yet** (a real program will want them):
  the `mem*` functions of `<malloc/malloc.h>` other than `malloc_size`, `stat` family wrappers beyond the BSD stubs, `getopt_long`.
- **setenv and unsetenv** (musl's) are not thread-safe: nothing locks the environment array, so two threads changing it at once can corrupt it. Values set are never freed on exit.
- **rand and srand** are Park and Miller's minimal standard generator (`glue/rand.c`), as the platform's: seed 1 by default, a zero state acts as 123459876. `srandom`, `random` and `rand_r` are absent.
  `qsort_r` takes the platform's argument order (`glue/qsort_r.c`); musl's GNU-order one is removed by `libc/patches/0005-qsort-no-gnu-qsort_r.patch`.
- **time, clock, sleep and usleep**: `time` is `gettimeofday` seconds, `clock` is user plus system CPU time from `getrusage` in microseconds (`CLOCKS_PER_SEC` is 1000000), `sleep` and `usleep` sit on `nanosleep`
  and are never cut short (there are no signals), so `sleep` returns 0. No timezone code: `localtime`, `mktime` and `tzset` are absent.
  `gmtime`, `gmtime_r`, `timegm` and `strftime` (musl's, C locale, plus `libc/patches/0006-strftime-z-utc.patch`) report UTC: `%z` ignores `tm_gmtoff` and prints `+0000` (matching the platform under `TZ=UTC`), `%Z` prints `tm_zone` when set (even for `tm_isdst < 0`), `UTC` when null with `tm_isdst >= 0` (the platform prints spaces for `tm_isdst > 0`) and empty when null with `tm_isdst < 0`, while `%s` subtracts `tm_gmtoff`. A year above 9999 prints as `+10000` (the platform prints `10000`), and the corpus leaves out years below 1900 where the platform's `timegm` does not round-trip.
- **sscanf** is musl's (`vfscanf.c`, `vsscanf.c`, C locale). `%lc`, `%ls`, `%m` and `%p` are not compared with the platform, and inputs that overflow a conversion are not either (undefined by the standard).
- **getopt** (`getopt`, `optarg`, `optind`, `opterr`, `optopt`, `optreset`; musl's file plus `libc/patches/0003-getopt-darwin.patch`) follows the platform: the messages read `NAME: illegal option -- C` and
  `NAME: option requires an argument -- C` with argv[0] as given, `optreset` clears only the position inside a bundle (it does not reset `optind`), `optopt` is set for every option returned, a `-` or `+` in the option
  string is an ordinary character (a lone `-` argument is returned as the option `-` when the string lists it, and ends the options otherwise), and `getopt_long` is absent. A non-ASCII option character is read as a multibyte character, where the platform reads one byte at a time.
- **`getline` after EOF** leaves the buffer as it was, where the platform's NUL-terminates it (unspecified by POSIX; the D0 test does not print it).
- **The stack guard** comes from `getentropy` at initialisation, so code that runs before the libSystem initialiser (none today) sees a zero guard.
- **Build needs the network once** (`libc/fetch.sh` clones musl at the pin into `build-macos/musl`, or `MUSL=` names a tree) and `patch`.
  `MUSL_UNPINNED=1` skips the pin check and exists for the mutation probes only.
- **Paths with spaces**: `build.sh`, `build_libc.sh` and `libc.sh` expand object lists unquoted; run them from a path without spaces.
- **Heap limits**: a double free of a block over 128 KiB (unmapped) is not detected, and the 256 KiB bump arena can waste up to 128 KiB of its tail
  when a request does not fit.

## Stage 5 (dlopen family, image list, thread-local variables)

- **dlopen family**: `dlopen`, `dlsym`, `dlclose`, `dlerror`, `dladdr` forward to the entry points dyld publishes (`libsystem_dl.c`). dlerror texts are dyld-852's, for
  example `dlopen(/app/lib/libNone.dylib, 2): image not found` (the platform's current dyld words some of them differently and lists the paths it tried).
  The calls run under libSystem's global dyld lock, with the race guard of Stage 6, below. `dlopen_preflight` and `dlopen_audited` are not exported. Paths are confined to the root
  as for startup loads, and a path outside it is refused.
- **Image list**: `_dyld_image_count`, `_dyld_get_image_header|name|vmaddr_slide` and the add and remove callbacks forward to dyld. Without a shared cache the
  list is the program, libSystem and what was loaded since, so counts differ from the host's (the test compares facts that hold on both). `_dyld_get_image_slide`,
  `_dyld_get_image_header_containing_address` and the `dyld_process_info` family are not exported. The remove callback runs while the image is still listed.
- **Thread-local variables** (`libsystem_tlv.c`, `libsystem_tlv.s`): per thread since stage 6 (one block per image and thread, allocated on first use, freed at thread exit; up to 4096 images, alignment up to 16 KiB; `tlv.sh`). Descriptors are rewritten when dyld reports the image, so a variable touched by an initialiser that runs before libSystem's own (none can: libSystem initialises first) would stop with `used before its image was registered`. `_tlv_atexit` destructors run at the exit of the thread that registered them, newest first, and on `exit` before the atexit handlers as on the host; a C++ runtime that registers them per variable has not been tried (no C++ guest yet). dyld never unloads an image that has thread-local variables (a dlclose keeps them usable, as on the host).

## Stage 6 (threads in the private libSystem, arm64)

What exists: `pthread_create/join/detach/self/equal/exit`, attributes (stack size, detach state), mutexes (normal, errorcheck, recursive), condition variables
(no timed wait), `pthread_once`, 64 thread-specific keys with destructors (up to four rounds); per-thread errno, thread-local storage and dlerror buffer; locks for the
heap, stdio, the exit-handler list and the global dyld lock; a per-call request buffer in `bootstrap_look_up`. Each piece has a script and mutation probes:
`threads.sh` (thread start, thread table unit), `lock.sh` (locks and the `ulock` constants), `pthread.sh` (POSIX calls against the host, exit, cond, keys),
`libc_threads.sh` (heap, stdio, errno), `tlv.sh` (thread-local storage, 40 dlopen'ed images with variables tested, alignments of 32 and 4096 tested, 500 threads leave
the heap bounded), `dl.sh` (dlopen under threads, the race guard, the dlerror buffer) and `tests/mldr/macos/libsystem_thr_mach.sh` (four threads on
`bootstrap_look_up` and `mach_msg`, raw and host-fallback paths, mutations `bs_static` and `fb_shared`). `run.sh` runs the dyld-port ones, `tests/mldr/macos/run.sh`
the Mach one.

- **Lost assurance.** The first form of `threads.sh` attached a debugger to show that a guest thread's entry runs above the host's thread start routine. That step
  needs a debugger attach, so it is gone and nothing replaces it. What stays: `mut_launch` (the service runs the function on the calling thread) fails the
  probe, so threads are distinct host threads with their own `tpidrro_el0`, and `thread_unit.c` pins the thread table; neither can see which host routine started
  the thread.

- **The guest runtime depends on the host libpthread.** A thread is started by the launcher's thread service (`launch.c`, `thread_service=HEX` in the apple vector)
  through the host's public POSIX `pthread_create`; the guest never links libpthread, but its threads run on host-created threads (`threads.sh`, mutation
  `mut_launch`). A launcher that is not a host process would need another start routine. Rejected: raw `bsdthread_create` (enters host code) and Mach thread creation.
- **A launcher without a thread service** (the in-launcher driver of `tests/mldr/macos`) still runs the private libSystem: the spawn returns ENOSYS and everything
  else works on the main thread.
- **Only our own `pthread.h` initialisers are supported** (`PTHREAD_MUTEX_INITIALIZER` is `{0,0,0,0}` there). A guest built against the platform SDK writes a
  nonzero signature into the first 8 bytes of a statically initialised `pthread_mutex_t`; `libsystem_pthread.c` reads that word as "held", so the first lock
  hangs without a check. A held lock word is only 1 or 2 (`libsystem_lock.c`) and the platform's static-init signatures (0x32AAABA1, 0x32AAABA2, 0x32AAABA7, from the
  public SDK headers) are larger, so `pthread_mutex_lock` and `pthread_mutex_trylock` return EINVAL on a word above 2 instead of hanging (`pthread.sh`,
  mutation `foreign_init_accepted`); such guests must call `pthread_mutex_init`. No other part of the SDK layout is assumed.
- **Thread key 0 and owner 0 are reserved** (`libsystem_thread.c` free-slot marker, `pthread_mutex_t` owner word): a thread whose masked `tpidrro_el0` is 0
  would silently fail to register, and a mutex owned by it would read as unowned. The kernel gives every thread a nonzero value in practice; not enforced.
- **`pthread_attr_getstacksize` reports an invented 512 KiB** (`libsystem_pthread.c`) for an unset size; the host default used when the stack size is 0
  may differ.
- **Key set/get read `key_used` without the key lock** (`libsystem_thread.c`): a `pthread_setspecific` racing a `pthread_key_delete` of the same key can leave a stale
  value in a thread. POSIX leaves that use undefined.
- **`pthread_once` does not recover** if the init function leaves other than by returning: the state stays "running" and waiters sleep for ever; a reentrant
  `pthread_once` on the same control deadlocks. POSIX leaves both undefined.
- **Threads that did not start through the launcher's thread service share the fallback state** (`libsystem_thread.c`). Such a thread (only reachable with
  hand-written assembly or a raw syscall) is not in the table, so it shares `fallback_errno`, `fallback_tlv` and the thread id 0x3fffffff with every other one;
  two of them would look like the same owner of a stdio lock and could corrupt a FILE.
- **Per-access table scan** (performance only): `libsystem_errno_ptr`, `libsystem_tlv_state` and `libsystem_thread_id` scan up to 256 table slots on every errno
  or thread-local access. A cache keyed by `tpidrro_el0` would remove it.
- **dlopen against dlclose, and `dl_gate`.** dyld lets go of its global lock early while a dlopen runs the new image's initialisers, and afterwards updates that
  image's load state without holding it. The "in use" mark that a dlclose on another thread resets for every image while it collects unused ones sits in the
  same word, so the unlocked update can wipe the mark of an image that is still in use; dyld then deletes it and a later `dlsym` or `dlclose` of its handle says
  `invalid handle`. Two threads loading, calling and unloading different dylibs hit this in 1 to 4 of 100 runs of the old test. libSystem's guard (`libsystem_dl.c`):
  `dlopen` claims "in flight" before it takes dyld's lock; `dlsym` and `dlopen` wait until no other thread's dlopen is in flight; `dlclose` takes the lock first and
  checks the count while holding it (checking first leaves a gap, `dl_threads closerace` pins that with a test hook), and lets go and retries until the count is
  zero. The same window exists in upstream dyld; the thorough fix is a dyld patch that moves the mark out of that word, not made here.
  A wait gives up after about 10 s of nanosleeps (100,000 sleeps of 100 us; each took about 384 us on this host, so roughly 4x that in wall time here; a cold first load of a fresh dylib took 2.6 s, 1 s failed cold runs) and then fails loudly instead of racing: `dlclose` returns -1, `dlsym` and `dlopen` return NULL, with the dlerror text `dlclose: timed
  out waiting for a concurrent dlopen` (or `dlsym:` or `dlopen:`; `dl_threads timeout`). So an initialiser that waits on another thread's dlopen, dlsym or dlclose gets
  an error after the limit, not a deadlock and not a corrupted image list. Left over: a `dlclose` from a caller that already holds dyld's lock (an add-image callback,
  say) cannot let go of it and spins the full limit, then fails, while another thread's dlopen is in an initialiser. `dlsym`, `dlclose`, `dladdr` and the callback
  registrations also hold dyld's lock; `_dyld_image_count` and `_dyld_get_image_*` do not. `dl_threads load` catches removing `dlclose`'s own lock
  (mutation `dlclose_unlocked`); the check order (lock, then count) is pinned by `dl_threads closerace`.
- **`pthread_exit` inside an `atexit` handler on the main thread** ends the process with status 0 and skips the remaining handlers (POSIX leaves it undefined; it does
  not hang).
- **Limits**: 256 live threads (a static table keyed by `tpidrro_el0`, searched linearly), 64 keys, 4096 images with thread-local variables (`tlv.sh` tests 40). Past them the process stops with a message (or `pthread_key_create` returns EAGAIN).
- **Not provided**: `pthread_cond_timedwait`, rwlocks, barriers, `pthread_attr_setguardsize`, thread names, cancellation, `pthread_kill`, process-shared mutexes, `fork`
  in a threaded guest, `pthread_exit` on the main thread (its behaviour inside an `atexit` handler is the entry above). `pthread.h` types are our own layouts, not the
  platform ABI. Mutex fairness is not promised.
- **`rt/rt_libc.c` keeps its stage-5 mutex stand-ins and no guest path reaches them.** dyld's lock helper and fork hooks live in a file this build does not compile, and
  `dlopen` takes the global lock through the helper table, that is libSystem's lock (`dl.sh`, mutation `dyld_lock_noop`). A real lock there would be dead code in an
  APSL file.
- **libcxxabi and libunwind inside dyld are built single-threaded** (`dyld-port/build.sh`, `_LIBCXXABI_HAS_NO_THREADS`, `_LIBUNWIND_HAS_NO_THREADS`), safe only while dyld's
  throws happen under the dyld lock; `dlopen` drops it before initialisers, so an exception thrown by dyld itself there is not covered.
- **A freed thread-local block is not reused by its thread**: blocks of an image that was dlclosed stay until thread exit (dyld never unloads such images).
- **Not covered by a threaded test**: FILEs made by `fopen` (all FILEs take the `__libc.threaded = 1` locks, only the standard streams are tested under threads),
  `calloc` and `realloc` under threads (they call the locked `malloc` and `free`).
- x86_64, i386 and ppc guests (in-launcher binder, FEX) are unchanged and single-threaded.
- **Process-global libc state under threads** (second libc batch; POSIX allows it): `rand` and `srand` share one generator, `gmtime` returns a pointer to one static `tm`,
  `getopt`'s `optind` and its position inside a bundle are global, and `setenv` and `unsetenv` assume a single mutator. None of them is thread-safe. `rand_r` is absent.
- **The corpus export gate** (`corpus.sh`, `libc/corpus/needs.txt`) checks that what the corpus programs import is in the tbd and in `needs.txt`, and the reverse for
  `needs.txt`. It does not reject an extra tbd export that is not in `needs.txt` (the same as in the pre-thread series); `tests/mldr/macos/libsystem_bsd.sh` is the backstop,
  comparing the tbd with `LIBSYS_EXPORTS` and with the dylib's export set.

## Stage 4c (B4 libc stragglers, 20 exports)

What exists: `scanf`/`fscanf`/`vscanf`/`vfscanf`/`vsscanf`, `fgetpos`/`fsetpos`, `tmpfile`, `putenv`, `posix_memalign`, `mkdir`/`rmdir`, `opendir`/`readdir`/`closedir`/`rewinddir`/`dirfd`, and `popen`/`pclose`/`system` (`288/288/288` `libSystem.B.dylib` / `libSystem.tbd` / `LIBSYS_EXPORTS` parity, zero rebase/bind fixups). Verified by `libc_stragglers.sh` (bidirectional 20-export gate, byte-identical host differential, 6 mutation probes).

- **`putenv` vs `getenv("")`**: `0004-env-one-rm-add.patch` matches host Darwin `putenv` (`NULL`, `""`, and missing `'='` return `-1` with `EINVAL`; `"=x"` and `"="` return `0` and leave `errno` unchanged), but musl's `getenv.c` still returns `NULL` for `getenv("")` after `putenv("=x")`. `putenv` shares the same unsynchronized `environ` caveat as `setenv`/`unsetenv`.
- **`tmpfile` entropy failure**: `tmpfile` creates `/tmp/tmpfile_XXXXXX` (`O_RDWR|O_CREAT|O_EXCL`, immediately unlinked) using `__randname` over `getentropy_`; if `getentropy_` fails, `__randname` calls `die` (exit 70) rather than returning `NULL`.
- **`posix_memalign` unmapped double-free**: alignments `> 16` allocate via `mmap` with a 32-byte `aligned_hdr` ending in `struct blk` (`ST_ALIGNED`), so `free` unmaps immediately and a double-free is not reported as a heap error (faults if still unmapped, same as blocks over 128 KiB / `ST_BIG`).
- **`dirent` ABI**: `opendir`/`readdir`/`closedir`/`rewinddir`/`dirfd` use Darwin arm64 `getdirentries64` (`1048`-byte 64-bit inode `struct dirent`, checked by `_Static_assert` in `libc/glue/dirent.c`). `rewinddir` resets both `lseek(fd, 0, SEEK_SET)` and `pos`. `mkdir`/`rmdir` are raw BSD stubs (`136`/`137`).
- **`popen`/`pclose`/`system` limits**: implemented in `libc/glue/proc.c` over raw `fork` (`2`), `wait4` (`7`), `execve` (`59`), and `dup2` (`90`) invoking `/bin/sh -c`. `popen` accepts `"r"`, `"w"`, `"re"`, and `"we"` and rejects `"r+"` (`EINVAL`); host Darwin rejects `"re"`/`"we"` and accepts `"r+"`. `pclose(NULL)` returns `-1` with `EINVAL` and non-`popen` `FILE *` returns `-1` with `ECHILD` (host Darwin leaves `errno` unchanged). `system` does not ignore `SIGINT`/`SIGQUIT` or block `SIGCHLD`. Two minor concurrency windows exist in multi-threaded callers: `popen` allocates `pipe` before acquiring `popen_lock`, and `pclose` unlinks the node before `fclose` closes the fd.
