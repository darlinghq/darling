# Known issues: FEX x86 harness (`emu/fex/macos/fex_host.cpp`)

- 4K-over-16K page protection enforcement (`gmem_set_strict(1)`, `fex_mem_emu.h`, `GuardedCodeViews`, `CanReadGuestCode`, `GuestMemAccess`) is now wired for Mach-O `x86_64` and `i386` guests (`tests/mldr/macos/x86guest/prot4k_run.sh`). Flat non-Mach-O test images still bypass `gmem`, split-lock cross-thread atomicity stays single-threaded, and x86_64 `GuestBase` address masking / sandboxing remains open (`PROVENANCE.md`).
- Misaligned locked operations that split a cache line use FEX's dual CAS (`StrictInProcessSplitLocks` is not set), which is not
  atomic across threads. See PROVENANCE.md. The harness runs a single guest thread, so nothing observes it.

# Known issues: Mach layer M0 (`machsrv`, `libsystem_mach.c`)

- machsrv's allowlist is accident prevention, not a security boundary: guest and launcher share one IPC space. The scan in
  `tests/mldr/macos/machlaunch_run.sh` found no send right to the real launchd behind `machsrv --run` (the only send right to a
  message queue is machsrv's), but host libSystem in that process could acquire one later.
- A host client using the public `bootstrap_look_up` against our server got kr 22 (`probes/mach/run.sh`, `e2_hostclient`); the cause
  is unexplained and nothing in M0 depends on it. Our own request and reply bytes work.
- Services launchd hands out SIGKILL a sender whose reply port is a plain receive port (see PROVENANCE, reply-port kind). Our
  `mach_reply_port` gives such a port, so a guest cannot yet message a proxied service; M1 needs `MPO_REPLY_PORT` reply ports.
- `bootstrap_port` and `mach_task_self_` were not exported in M0 (fixed in M2: exported in `libSystem.tbd` and initialized in `libsystem_dyld.c:libsystem_init()` when running under dyld; M0 launcher unit guests built with `-DLS_UNIT_TEST` still use `task_get_special_port` and `mach_task_self()`).
- `mach_msg` to a kernel object needs a reply port and a receive size (a send-only call returns KERN_INVALID_ARGUMENT), and every
  send costs one extra `mach_port_kobject` round trip to classify the destination.
- `dyld-port/run.sh` does not start its guest through machsrv yet (needs the full dyld build, not run here).
- Deliberate-kill probes (`MACH_KILLS=1`) leave crash reports in `~/Library/Logs/DiagnosticReports`.

# Known issues: Mach layer M1 (`machsrv` register, check_in, `--lock`)

- No cross-invocation rendezvous: one `machsrv` serves one guest tree, and `--lock FILE` only stops a second helper from starting
  on the same lock file (exit 5). A second `dmac run` cannot find a running helper's table; that needs a name in the real launchd
  or a port hand-over (M4), both of which touch the host namespace.
- The register ok-reply, the error codes (1101, 1102, 1103, 1105) and the check_in reply are ours and were never compared with a real
  launchd (answering a real register changes launchd state). Host public-API clients get kr 22 behind our server, so no real client
  has validated them.
- The register request's service port is read from descriptor 0: descriptor 1 is observed to be the domain port, so 0 is the port by elimination.
- Dead names are purged only when a request arrives (no notification port); an idle table can hold a dead entry until then.

# Known issues: Mach layer M2 (`libsystem/`, `dyld-port/rt/rt_mach.c`)

- `mach_msg_overwrite` in `dyld-port/rt/rt_mach.c` supports only in-place receive (`!rm || rm == m`) in raw trap `-47` mode; calls supplying a separate receive buffer (`rm && rm != m`) return `KR_NOT_SUPPORTED` (`46`). In `fallback` mode (`darling_mach_ops`), `mach_msg_overwrite` forwards directly to the host `-lSystem` implementation.
- `dyld-port/run.sh` itself still does not launch its test sequence through `machsrv`; real guest `dyld` + `machsrv` integration (`mach_task_self_`, `bootstrap_port`, `bootstrap_register`, `bootstrap_look_up`, allowlist rejection) is covered by `tests/mldr/macos/libsystem_m2.sh` and `tests/mldr/macos/mach_m3.sh`.

# Known issues: Mach layer M3 (`libsystem/mach_host_ops.h`, trap `-47` per-OS self-test)

- `dyld-port/rt/rt_mach.c` honors `darling_mach_mode=fallback` when passed via `apple[]`, whereas automatic failover on trap `-47` drift runs in `libsystem/libsystem_mach.c:libsystem_mach_init()` (guest `dyld` only uses `mach_msg` for optional observer notifications and runs before `libsystem_init()`). On a kernel where `-47` breaks in `dyld` itself, invoke the launcher with `GUEST_DARLING_MACH_MSG_MODE=fallback`.
- Host `-lSystem` 7-arg `mach_msg()` handles queue IPC in `fallback` mode, whereas kobject MIG sends (e.g. `3409`) via 7-arg `mach_msg()` still trigger `SIGKILL` (`EXC_GUARD`) on macOS 26.1. `task_get_special_port`, `task_set_special_port`, `semaphore_create`, `semaphore_destroy`, `host_get_special_port`, `host_request_notification`, `mach_port_request_notification`, `mach_make_memory_entry_64`, `thread_policy`, `mach_vm_map`, and `mach_vm_remap` therefore route via dedicated public host function pointers in `darling_mach_ops`; other future kobject MIG routines would similarly need host wrappers if fallback mode is active.
- The fallback table assumes the launcher links host `-lSystem` (which `dyld-port/launch.c` already does) and keeps `g_mach_ops` readable in the shared address space across the `br dyld.entry` handoff.

# Known issues: os_unfair_lock (`libsystem/libsystem_oslock.c`)

- Lock ownership is `libsystem_thread_id()`, a 256-slot scan per lock and unlock; T4 measures whether objc4's hot paths need a cheaper id.
  A reused thread slot inherits ownership of a lock its dead thread still held (the lock stays held and the new thread may unlock it).

# Known issues: libSystem additions for objc4 (`libsystem/libsystem_objcsup.c`, `libsystem_mach.c`)

- `thread_get_state` takes every arm64 flavor (the reply buffer holds the largest, ARM_NEON_STATE64 at 132 words); a too-small `*count` gets the kernel's KERN_INVALID_ARGUMENT. In the launcher's fallback mode `task_threads`, `thread_get_state` and the port-member calls return KERN_FAILURE, because the host `mach_msg` cannot reach kernel objects.
- `pthread_getname_np` with a zero size returns ERANGE (34) where macOS returns 0, and `backtrace` with a negative size returns 0 where macOS still
  writes frames.
- `vm_remap` is `mach_vm_remap` with pointer-sized arguments (objc's block trampolines use it). `abort_with_reason` and `abort_with_payload` print the reason and abort; there is no crash reporter.
- `backtrace` stops at a null, misaligned or non-ascending frame pointer, or one at or above the thread's stack top; code built without frame pointers ends the walk early. A thread whose stack top is unknown (not in the thread table) gets its first frame only.

# Known issues: the dyld calls objc4 makes (`libsystem/libsystem_dyld_objc.c`)

- There is no shared cache: `_dyld_get_objc_selector` returns NULL, `_dyld_for_each_objc_class` and `_dyld_for_each_objc_protocol` never call their block, `_dyld_get_shared_cache_range` returns NULL with length 0 and `dyld_shared_cache_some_image_overridden` is false.
- `dyld_program_sdk_at_least` knows two os-version sets, `dyld_fall_2018_os_versions` and `dyld_fall_2020_os_versions` (the ones objc4 asks about); another set prints a message and exits 72. A program with no build-version load command, or one for another platform than the asked one, answers false.
- `dyld_get_program_sdk_version` and `dyld_get_active_platform` are not exported: objc4 does not call them, and the G3 symbol audit lists only CoreFoundation, Foundation and AppKit as callers (the ICU and libxml2 sources were not available to check). They come with the task that needs them.
- A second `_dyld_objc_notify_register` replaces the callbacks, does not announce images again with mapped (dyld2 remembers which it announced) and sends init again to every image that is already initialised.
- `dlopen` called from inside a mapped callback hangs, on dyld2's own non-recursive image-list lock; the other queries, `dladdr` and `dlsym` work there. The host's behaviour was not checked.

# Known issues: locale and directories (`libsystem/libc/glue/misc.c`, `glue/dirent.c`)

- `setlocale` knows only "C" and "POSIX", and keeps one flag for all categories: setting LC_CTYPE to "POSIX" makes every category (and every query) answer "POSIX". "" means "C" (the environment's locale is not consulted), "C.UTF-8" and every other name return NULL, where the host accepts an installed locale. No locale data exists, so `localeconv`, `strcoll` and the ctype tables stay "C".
- `readdir` returns the 1048-byte `struct dirent` of the 64-bit inode ABI; `rewinddir` and `dirfd` are compiled in but not exported (the tbd decides); `telldir` and `seekdir` are not provided.

# Known issues: sscanf (musl's)

musl's number scanners do not backtrack over a partly matched number, Darwin's do; `libsystem_libcfn.sh` pins each guest result as a `div.` line that must differ from the host's:
- `"0x"` with `%x`: musl reports no match (0, nothing consumed); Darwin reads the `0` (1 match, value 0, 1 consumed).
- `"1e"` and `"1e+x"` with `%lf`: musl reports no match; Darwin reads the `1`.
- `"1.5e3"` with `%4lf`: musl reports no match (the exponent is cut); Darwin returns 1.5 after 3 characters.
- `"9223372036854775808"` with `%lld`: musl wraps to LLONG_MIN; Darwin saturates at LLONG_MAX.
- `"abc"` with `%5c`: musl stores the 3 characters but returns 0; Darwin returns 1.
- `"0x"` with `%i`: musl reports no match; Darwin reads the `0`.
- `%ms` (a POSIX extension that allocates): musl accepts it; Darwin rejects it.
`vfscanf` is not patched.

# Known issues: existing Darling code that will need a change on macOS hosts

- `src/frameworks/WebKit/Runner/WKRHostedView.m:256-265` shares its two frame buffers with `mach_make_memory_entry_64` over one plain
  `vm_allocate` region and never compares the returned entry size with the one it asked for. On XNU an entry made this way can come back
  only 128 MiB long and still report success, so a surface above about 16.7 million pixels (a 6K window; a 5K one fits) would be cut
  short. Not reproduced here: the code runs only on Linux Darling today. Fix: create the memory as the entry itself
  (`MAP_MEM_NAMED_CREATE`), map it, and check the size.

# Known issues: libobjc on the private libSystem (`libobjc/`)

- Thread-table scan: libSystem finds the calling thread (`self_thr`) by a linear scan of up to 256 thread-table entries. `os_unfair_lock`, `@synchronized` and autorelease-pool operations all ask for it, so each costs more the more threads exist (not the lock itself). libSystem is frozen, so this is recorded and not redesigned. The T4 review measured one thread looping `@synchronized` while 150 other threads exist: 5146 ns per call, the host 24 ns. A retain and a release of a plain object take 13.2 ns against 5.7 ns on the host; plain arm64 `ldxr`/`stxr` is used, not LSE, on purpose.
- Exceptions: an Objective-C or C++ exception thrown from a callback that a libSystem function calls (qsort, bsearch, pthread_once) unwinds through libSystem's frames only because libSystem and its libc objects are built with `-funwind-tables` for arm64; the x86_64 and i386 builds are unchanged. Hand-written assembly stubs in libSystem carry no unwind data, so an exception cannot unwind through a callback they invoke.
- Block trampolines (`imp_implementationWithBlock`) come from `libobjc-trampolines.dylib`, built beside libobjc from `objc-blocktramps-arm64.S`. A second `imp_removeBlock` of the same IMP, or `imp_getBlock` of a removed one, crashes on the host's libobjc and is not tested; our libobjc is the same code and was not probed either.
- `malloc_size` costs about 0.9 us a call: it validates the pointer with an `access()` system call under the heap lock (a literal, stack or freed pointer must answer 0 and the header before it may be unmapped). `realloc` and the zone size slot do not pay it twice. A cheaper check would first reject pointers outside the lowest and highest address the heap ever handed out, keeping `access()` for those inside; that is a few lines but not done here.
