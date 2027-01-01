# Guest dyld: known issues

- **`rt/rt_libc.c` mutexes do not lock** (APSL file, unchanged): they only stop the process (exit 70) if a second thread enters while the lock is held. Since stage 6 no guest path reaches them: dyld takes its global lock through libSystem's helper table (see Stage 6, below).
- Exceptions and the C++ runtime are built single-threaded (`_LIBCXXABI_HAS_NO_THREADS`, `_LIBUNWIND_HAS_NO_THREADS`):
  one global exception state, safe only while dyld's own throws happen under the dyld lock; dlopen drops that lock before initialisers, as dyld does (stage 6, below).
- `mach_msg` and `mach_msg_overwrite` (in-place and distinct `rm != m`, with `rl < ssz` staged on a 4 KiB stack buffer; `ssz > 4096` returns `KR_NOT_SUPPORTED` (46)) run via trap -47 in `rt/rt_mach.c`; no observer notification is wired yet.
  one global exception state, safe only under the dyld lock above.
- `mach_msg` and in-place `mach_msg_overwrite` (`!rm || rm == m`) run via trap -47 in `rt/rt_mach.c`; distinct `rm != m` still returns `KR_NOT_SUPPORTED` (46), and no observer notification is wired yet.
- Sibling guest rendezvous and `posix_spawn` bootstrap-port inheritance are verified under one `machsrv --run ... --also ...` invocation (Mach M4, `tests/mldr/macos/mach_m4.sh`). Cross-invocation discovery of an already-running external helper by an unrelated `dmac run` remains deferred.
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
- **Locale and wide characters**: C locale only, `MB_CUR_MAX` is 4 (UTF-8), `setlocale`, `wchar` functions, `iconv`, `wprintf` and the `scanf` family other than `sscanf` are absent; `isalpha(200)` is 0. `strerror` covers errno 0 to 107 in our own wording, with the conventional phrase kept for 27 of them (`glue/strerror.c`, `libc/strerror_kept.tsv`); the other texts differ from the platform's by design (`strerror(0)` is "No error"). The unknown-number buffer of `strerror` is static and not thread-safe; `strerror_r` (XSI form) is thread-safe.
- **stdio buffering**: musl's policy: stdout is line buffered only when `isatty(1)` at startup, otherwise fully buffered (1024 bytes, `BUFSIZ`), stderr unbuffered, stdin
  buffered; `exit` flushes after the `atexit` handlers, `_exit` and `abort` do not (same as the platform). `fflush(NULL)` walks only streams opened with `fopen`/`fdopen` plus the three standard streams.
- **malloc (one lock for the whole heap since stage 6) never coalesces or splits and never returns small blocks to the system**: a freed block goes back to its size class (quarter-octave
  classes up to 128 KiB), blocks over 128 KiB are mapped and unmapped directly. Fragmentation across classes is possible. `free` of a block that is already free or of a
  pointer malloc did not return aborts with a message; there is no libc `memalign`.
  `malloc_zone_*` is a thin layer over this one heap: `malloc_default_zone`, `malloc_zone_{malloc,calloc,realloc,free,memalign,from_ptr,batch_malloc}` and `malloc_good_size`.
  The entry points call through the zone's own slots, so a caller-built zone (CFAllocator) works; `malloc_zone_memalign` is NULL for a zone older than version 5 or with
  no `memalign` slot, or for an alignment below 8 or not a power of two (the slot is not called, errno untouched), and `batch_malloc` is 0 for a NULL slot.
  `malloc_zone_malloc` and `malloc_zone_realloc` return NULL without calling the slot or setting errno for a size of 2^64 - 2^15 and up (the threshold measured on macOS 26.1).
  `malloc_zone_from_ptr` and the default zone's size slot read the block header under the heap lock, so a concurrent free of a large block does not fault them. `malloc_zone_from_ptr` is NULL for anything that is not the start of a live block (stack, static, text, freed), as the platform's; an interior
  pointer is NULL unless the 16 bytes before it look like a header (a forged header gives a false positive; the platform returns NULL); `malloc_size` of such a pointer is not checked (the platform returns 0). `malloc_good_size` is the exact block size up to 128 KiB and, above it, the
  platform's 16 KiB rounding, while our block holds 16 bytes less than that (its header), so `malloc_size(malloc(n))` can be below `malloc_good_size(n)` there.
  Deliberately not exported (no caller in the tree: libdispatch's zone allocator is compiled out): `malloc_create_zone`, `malloc_set_zone_name`, `malloc_zone_valloc`,
  `malloc_destroy_zone`, `malloc_zone_batch_free`, `malloc_get_zone_name`, zone register/statistics/introspection, and `random`/`srandom`/`initstate`/`setstate`.
  `realloc(p, 0)` returns a new minimum block and frees `p`, as the platform's plain `realloc` does (measured). `malloc_zone_realloc(zone, p, 0)` also does that here, but the
  platform's returns `p` itself in place (measured for 16, 48 and 200 bytes): a deviation.
- **No signals**: `abort` is `kill(getpid(), SIGABRT)` then `_exit(134)`; `setjmp` does not save the signal mask (`sigsetjmp` is the same code).
  `__stack_chk_fail` writes a line and aborts.
- **Not exported yet** (a real program will want them):
  `scanf`/`fscanf`/`vsscanf` and the other `scanf` forms on arm64, `fgetpos`, `tmpfile`, `popen`, `system`, `putenv`, the `mem*`
  functions of `<malloc/malloc.h>` other than `malloc_size`, `malloc_good_size` and the zone calls above, `stat` family wrappers beyond the BSD stubs, `readdir`.
- **setenv and unsetenv** (musl's, `libc/patches/0004-env-one-rm-add.patch`): changes to the environment take one lock, which the time zone code also takes to copy `TZ`. `getenv` takes no lock and these functions free the strings they replace or remove. The platform does so only in part: when a new value fits the old block it writes it in place, so a saved `getenv` pointer, or a string shared with a copied `environ` array, stays valid there and dangles here (changing this is later work). So a pointer from `getenv` can go stale, and a `getenv` in one thread racing a change in another can fault. The array is kept when `setenv` or `putenv` moves away from one the program replaced, as on the platform, so that a saved `environ` can be put back. That memory is lost each time, and it is more than the platform loses: 10000 rounds of swapping `environ` with 300 variables reach 30.8 MB here and 4.1 MB there. Growing an array they made uses `realloc`, which can move it. Values set are never freed on exit. `getenv("K=")` finds `K` on the platform and returns NULL here. A width above 32 bits in a `scanf` format wraps.
- **rand and srand** are Park and Miller's minimal standard generator (`glue/rand.c`), as the platform's: seed 1 by default, a zero state acts as 123459876. `srandom` and `random` are absent. `rand` is not thread-safe.
  `qsort_r` takes the platform's argument order (`glue/qsort_r.c`); musl's GNU-order one is removed by `libc/patches/0005-qsort-no-gnu-qsort_r.patch`.
- **Exceptions through libSystem** (arm64): `qsort`, `qsort_r` and `bsearch` have unwind tables, so a comparator may throw. `localtime.c` (no callback) and libSystem's own `libsystem_*.c` objects have none, `libsystem_dyld.c` with the `atexit` handlers among them: an exception out of `pthread_once`, or out of an `atexit` handler run by `exit()`, reaches the caller on the platform and ends the program here. The x86_64, i386 and ppc builds have no unwind tables at all.
- **Not covered by the corpus**: `time` one second late (its row allows a second), an error from `getrusage` in `clock` (no way to make it fail), and `usleep` hiding `EINTR` (`_sigaction` is not exported, so a guest cannot be interrupted).
- **time, clock and usleep**: `time` is `gettimeofday` seconds, `clock` is user plus system CPU time from `getrusage` in microseconds (`CLOCKS_PER_SEC` is 1000000), `usleep` sits on `nanosleep`; `sleep` is `glue.c`'s and returns the seconds left after `EINTR`. Time zones are the next bullet.
  `gmtime`, `gmtime_r`, `timegm` and `strftime` (musl's, C locale, plus `libc/patches/0006-strftime-z-darwin.patch`): `%z` ignores `tm_gmtoff` and prints the zone's offset for `tm_isdst` (empty when negative), `%Z` prints `tm_zone` when set, else `tzname[tm_isdst > 0]` (empty when negative), as the platform does. `%s` is `mktime` of a copy of the `tm`, so `tm_gmtoff` is not read. `%-z` and `%_z` print `+0545` where the platform prints `+545` and `+ 545` (musl's behaviour). `timegm` at the limits of `tm_year` returns a time where the platform returns -1 (musl's). A year above 9999 prints as `+10000` (the platform prints `10000`), and the corpus leaves out years below 1900 where the platform's `timegm` does not round-trip. `%k`, `%l`, `%v` and `%+` are missing, and any unknown conversion makes `strftime` return 0, where the platform prints them or copies the letter. An out-of-range `tm_mon` or `tm_wday` prints `-` (the platform prints `?`), a width as in `%5d` or `%10Y` is honoured (the platform copies the text), and `timegm` works before 1900, where the platform returns -1. Also: `difftime` overflows past 63 bits (`difftime(INT64_MAX, -1)` is -9.2e18, the platform's 9.2e18); a `timegm` overflow sets `errno` 84 (the platform leaves 0); `%I` for `tm_hour` 25 prints 13 (the platform 01); `%g` and `%C` differ for years below 0. That `clock` adds the system time to the user time is not tested.
- **Time zones**: `localtime_r`, `tzset`, `timezone` and `tzname` are Darwin's own tzcode, `stdtime/FreeBSD/localtime.c` of Darling's Libc at the pin in `libc/fetch_darling.sh`; `localtime`, `mktime`, `daylight` and `tzsetwall` are not exported. `localtime.c` is built for arm64 only.
  Measured on 2026-12-27 against macOS 26.1 (25B78, tzdata 2026f): no difference in `tzname`, `timezone`, `localtime_r` at 18 instants from INT64_MIN to INT64_MAX and on a 5-day grid from 1880 to 2420, for each of 604 files of `/var/db/timezone/zoneinfo`, 525 TZ strings, 480 and 270 damaged copies of zone files, 142 hand-edited Berlin files and 41 other names, rules and `zic` outputs. These ran through the built dylib.
  - `TZDIR` is `/usr/share/zoneinfo`, as in Darling (on macOS a link to the platform's `/var/db/timezone/zoneinfo`).
  - A `TZ` that names a FIFO blocks for ever with the zone lock held (the platform blocks too).
  - There is no `fork` in this libSystem yet: whoever adds it must reset the zone and environment locks in the child.
  - A changed zone file: the platform is told by notifyd and reads it again; we are not. With TZ unset, a new `/etc/localtime` (its modification time) is noticed. With TZ set, the loaded copy stays until TZ names something else. Truncating or rewriting the file cannot fault, since it was read into memory, not mapped.
  - A `tm_zone` points into the loaded zone's abbreviation table, which the next zone overwrites: no fault, but an old `struct tm` then shows other letters. The platform's `tm_zone` also changes after `tzset` (it shows the new zone's name), but not necessarily to the same text.
  - A TZ rule whose name has 511 letters and whose DST name is empty indexes one byte past the abbreviation table upstream. `libc/darling-patches/0002` gives the DST name the empty string instead. The platform has the same read: it shows the same empty name, unless a zone file with leap entries was loaded before, when it shows their bytes and we do not.
  - A successful `tzset` for a TZ value that names no zone file can leave `errno` 2 (upstream code).
  - `tzload` leaks the open zone file when its buffer allocation fails (upstream code).
  - A TZ value of more than 255 bytes is parsed again on every call, so `localtime_r` is slow with one (the platform too).
  - `tzset` and `localtime_r` share one lock that is not a reader/writer lock: concurrent `localtime_r` calls wait for each other.
  - `strftime` reads `tzname`, `timezone` and the name table after `tzset` without that lock, so a concurrent `TZ` change can mix two zones. `tzset` with `TZ` unset also reads and writes zone state without the lock.
  - Under ASan and UBSan the same inputs gave no memory fault reported by ASan and no hang. UBSan reports undefined behaviour in the upstream file, left as it is: a left shift of a negative value when it decodes a file's numbers, signed overflow for times or transitions near the ends of `time_t`, and `ats[-1]` read, inside the same struct, in two places: when a file with no transitions is extended from its footer, and in `localtime_r` after `TZ` is set empty following a zone whose rules repeat (the empty-`TZ` branch keeps that zone's repeat flags, so `localtime_r` also returns no result for late times, as on the platform).
- **sscanf** is musl's (`vfscanf.c`, `vsscanf.c`, C locale). Known differences, measured against macOS 26.1: the platform converts a bare `0x` prefix (`%i`, `%x`, `%lf`) as 0, takes `1e`, `1e+`, `100ergs` (`%lf`) as the number before the `e`, takes `infinit` as infinity and `nan(` as NaN, where musl reports no conversion for all of these; for `%'d` over `1,000` the platform returns 0 and ours -1. Also: `%3c` on 2 bytes (host 1, ours 0); `%qd` (the host converts, ours -1); the unknown conversions `%k`, `%D`, `%b` and `%-d` (host 0, ours -1); `"%d%"` on `1` (-1, 1); `%[` without `]` (the host takes the rest as the set, ours -1); `%ms` allocates in ours, where the host returns 0; a failed number match (integer or float) sets errno 22 in ours and 0 on the host; an overflowing `%ld` gives `LONG_MAX` on the host and -1 in ours, both with `ERANGE`. `%lc`, `%ls` and `%l[` count their width in bytes, so a width that ends inside a character (`%lc` without a width on any non-ASCII one) returns -1. `%5%` and `% d` give -1 in ours (the host matches `%5%`, `% d` gives 0); an unknown letter after a size modifier (`%lk`) gives -1 (the host 0); `0x1p` gives 0 (the host 1). Undefined size and conversion pairs differ: `%hf`, `%hhf`, `%llf` and `%jf` store a `float` on the platform and return 0 in ours; `%zf` and `%tf` store a `double` in ours; `%zs`, `%zc`, `%z[` and the `t` forms store wide characters in ours, so they write four times the bytes. `%lc`, `%ls` and `%p` are not compared with the platform, and other overflowing inputs are not either (undefined by the standard).
- **getopt** (`getopt`, `optarg`, `optind`, `opterr`, `optopt`, `optreset`; musl's file plus `libc/patches/0003-getopt-darwin.patch`) follows the platform: the messages read `NAME: illegal option -- C` and
  `NAME: option requires an argument -- C` with argv[0] as given, `optreset` clears only the position inside a bundle (it does not reset `optind`), `optopt` is set for every option returned, a `-` or `+` in the option
  string is an ordinary character (a lone `-` argument is returned as the option `-` when the string lists it, and ends the options otherwise), and `getopt_long` is absent. A non-ASCII option character is read as a multibyte character, where the platform reads one byte at a time.
- **`getline` after EOF** leaves the buffer as it was, where the platform's NUL-terminates it (unspecified by POSIX; the D0 test does not print it).
- **The stack guard** comes from `getentropy` at initialisation, so code that runs before the libSystem initialiser (none today) sees a zero guard.
- **Build needs the network once** (`libc/fetch.sh` clones musl at the pin into `build-macos/musl`, or `MUSL=` names a tree) and `patch`. `libc/fetch_darling.sh` fetches Darling's Libc into `build-macos/darling-libc`, unless `DARLING_LIBC=` names a tree or `darling-libc` already stands next to musl; nothing is fetched next to musl. A suite that builds a copy of `libsystem/` with neither of the two fetches into a stray `build-macos/` relative to the copy, under its output directory.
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
(timed wait added in stage 7 via `ulock_wait2`), `pthread_once`, 64 thread-specific keys with destructors (up to four rounds); per-thread errno, thread-local storage and dlerror buffer; locks for the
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
  mutation `foreign_init_accepted`); such guests must call `pthread_mutex_init`. The same applies to `pthread_rwlock_t` (SDK `PTHREAD_RWLOCK_INITIALIZER` signature `0x2DA8B3B4` exceeds `2`, so all rwlock ops except `pthread_rwlock_init` return `EINVAL`; `rwlock.sh`). No other part of the SDK layout is assumed.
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
- **Not provided**: barriers, `pthread_attr_setguardsize`, thread names, cancellation, `pthread_kill`, process-shared mutexes, `fork`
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

## Stage 7 (private `libc++abi.dylib` and `libunwind`, C2a)

What exists: thread-safe `libc++abi.dylib` built from pinned LLVM `libcxxabi`, `libunwind`, and `libcxx` headers at `-O2` with `-nostdinc -nostdinc++` against the private `libSystem.B.dylib` (25 objects, 30 imports, 405 exports; `libcxxabi/build.sh`), plus `pthread_cond_timedwait` (via `SYS_ulock_wait2`), writer-preferring `pthread_rwlock_*` (7 exports), `_dyld_find_unwind_sections` (in `mach-o/dyld_priv.h` to avoid colliding with `libunwind`'s `AddressSpace.hpp`), and `pthread_mach_thread_np`. Covered by `pthread.sh`, `rwlock.sh`, `unwind_sections.sh`, `mach_thread_np.sh`, `libcxxabi/hdr_check.sh`, `libcxxabi/build.sh`, and `cxx.sh` (single-thread host differential, `std::terminate`, threaded throws, dynamic `DwarfFDECache` `wrlock` resize/iterate contention, TLV destructor on `pthread_exit`, slow static guard race, and 7 mutation probes).

- **`__cxa_demangle` is a stub** (`libcxxabi/cxa_demangle_stub.c`): always returns `NULL` with `*status = -1` (no demangler compiled in). `std::terminate` prints mangled names such as `8CrossErr`.
- **`dlclose` after a cross-image throw crashes in `exit()` (`rc=139`)**: observed on both Apple host macOS dyld and our guest dyld when `dlclose` runs after catching an exception thrown from that `dlopen`'d dylib. `cxx_main.cpp` and `cxx_threads_main.cpp` intentionally keep thrown-from dylibs mapped across exit.
- **Static-image `DwarfFDECache::findFDE` (`rdlock`) is uncontended by `libcxx_dwarf.dylib` throws**: on arm64, `ld64` encodes a non-zero `fdeSectionOffsetHint` in `__unwind_info`, so `UnwindCursor.hpp` jumps straight to the FDE and skips `DwarfFDECache`. `cxx_threads_main.cpp` contends `DwarfFDECache`'s `wrlock` via `__unw_add_dynamic_fde`, `__unw_remove_dynamic_fde`, and `unw_iterate_dwarf_unwind_cache` instead; `rdlock` vs `wrlock` is verified separately in `rwlock.sh`.
- **`libc++.1.dylib` is built in Stage 7b / C2b below** (without localization, `wchar_t`, `filesystem`, or aligned `operator new`).
- **dyld's own internal C++ runtime remains single-threaded** (`_LIBCXXABI_HAS_NO_THREADS`, `_LIBUNWIND_HAS_NO_THREADS` in `dyld-port/build.sh`); C2a builds the separate guest-facing `libc++abi.dylib`.

## Stage 7b (private `libc++.1.dylib`, C2b)

What exists: arm64 `libc++.1.dylib` built from 40 non-localization/non-filesystem LLVM `libcxx` sources at `-O2` with `-nostdinc -nostdinc++ -fno-aligned-allocation -D_LIBCPP_DARLING_NO_GCC_EMPTY_STRING_CHECK=1` against our clean-room headers and private `libSystem.B.dylib` (40 objects, 105 imports, 436 exports; re-exports `/usr/lib/libc++abi.dylib` via `LC_REEXPORT_DYLIB`; zero `_dlopen`/`_dlsym` imports). Also adds clean-room `uchar.h` (opaque 128-byte `__mbstate_t` / `mbstate_t`), partial ISO C99 `math.h` (incl. `nexttoward{,f,l}`), `remove`/`arc4random`/`strerror_r`/`clock_gettime` declarations, and implementations of `clock_gettime` (`gettimeofday` + arm64 `cntfrq_el0`/`cntvct_el0`), POSIX XSI `strerror_r`, and `arc4random` (`getentropy_`). Covered by `libcxx_sys.sh` (3 mutations), `libcxx/build.sh`, and `libcxx.sh` (links `-lc++.1` alone, host differential, threaded runtime, 4 mutations).

- **Excluded / deferred features**: localization (`fstream`, `ios`, `ios.instantiations`, `iostream`, `locale`, `ostream`, `regex`, `strstream`), wide characters (`wchar_t`), `filesystem` (note: upstream `path.h`/`filesystem_error.h` are not guarded by `_LIBCPP_HAS_NO_FILESYSTEM`, so including `<filesystem>` for `path`/`filesystem_error` compiles but fails to link), time zone database, standard library modules, `new.cpp` (unaligned `operator new`/`delete` come from `libc++abi.dylib`), and aligned `operator new`.
- **`std::atomic::wait` uses timed-backoff polling**: `-D_LIBCPP_SRC_INCLUDE_APPLE_AVAILABILITY_H` suppresses `_LIBCPP_USE_ULOCK` in `atomic.cpp`, so `atomic::wait`/`notify_*` use libc++'s portable polling fallback rather than `ulock`.
- **`std::thread::hardware_concurrency()` returns `0`**: `sysconf(_SC_NPROCESSORS_ONLN)` is not provided by the private `libSystem.B.dylib`.
- **No floating-point `std::from_chars`**: LLVM 19.1.7 `libc++` provides `std::to_chars` (Ryu) for floating-point (`float`, `double`, `long double`) and integer `std::from_chars`, not floating-point `std::from_chars`.
- **`clock_gettime` edge**: `clock_gettime(CLOCK_REALTIME, NULL)` returns `-1`/`EFAULT` rather than crashing.
- **No math library implementation**: `libc/include/math.h` provides declarations only for libc++ headers (no `libm` functions exported).
- **Thread-local variables** (`libsystem_tlv.c`, `libsystem_tlv.s`): one storage block per image with `__thread_vars`, allocated on first use, so exactly one thread
  (the main one) is supported; a second thread would share it. At most 32 images may carry them (the process stops with a message past that). Sections aligned
  beyond 16 bytes stop the process. Descriptors are rewritten when dyld reports the image, so a variable touched by an initialiser that runs before libSystem's own
  (none can: libSystem initialises first) would stop with `used before its image was registered`. `_tlv_atexit` destructors run at `exit` (the only thread's exit), newest first, before the atexit handlers as on the host; a C++ runtime
  that registers them per variable has not been tried (no C++ guest yet). dyld never unloads an image that has thread-local variables (a dlclose keeps them usable, as on the host).

## Mach layer M6 (guest-side vchroot)

- **Compatibility layer, not a sandbox.** Guest-side vchroot remaps input paths inside private `libSystem.B.dylib` (`open`, `openat`, `unlink`, `chdir`, `access`, `stat`, `lstat`, and musl `fopen` via `SYS_open` in `__syscall3`) and strips/unexpands output paths (`fcntl(F_GETPATH)`, `getcwd`, `_NSGetExecutablePath`). Uncooperative guest code executing a raw `svc #0x80` bypasses `libSystem` completely and reaches the host kernel directly.
- **Outside-root `exec_path` / cwd fallback.** If `vchroot_active()` is true and `exec_path` or host cwd ever lies outside `--root`, `vchroot_unexpand` returns `-1` and `_NSGetExecutablePath` / `libsystem_vchroot_strip` leaves the host path unchanged (matching the Stage 2 dyld rule that guest executables must reside under `--root`; `launch.c` also `chdir`s into `--root` when started outside it).
- **Single-threaded `.bss` state, `fcntl` ABI, and flag ordering.** `libsystem_vchroot.c` is single-threaded like the rest of private `libSystem`. `fcntl` reads the optional third argument via `va_arg` unconditionally (matching the arm64 Darwin `STUBV` ABI in `libsystem.s`). `launch --root --vchroot DYLD PROG` consumes `--vchroot` as the `--root` argument.

## Non-arm64 guest libSystems (ppc, i386, x86_64)

- **Single-threaded; locks are no-ops there.** These guests run one thread, so `libsystem_st.c` supplies empty `libsystem_lock`, `libsystem_unlock`, `libsystem_wait_word` and `libsystem_wake_word`, a 4 KiB `vm_page_size`, and inactive `vchroot_active` / `vchroot_unexpand` (no path remap). The arm64 `libsystem_lock.c` (ulock asm) is not linked into them. A guest that starts a second thread, or relies on `--vchroot`, is unsupported until the MT plan brings guest threading through the upstream libs.
