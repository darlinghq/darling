# Known issues: FEX x86 harness (`emu/fex/macos/fex_host.cpp`)

- 4K-over-16K page protection enforcement (`gmem_set_strict(1)`, `fex_mem_emu.h`, `GuardedCodeViews`, `CanReadGuestCode`, `GuestMemAccess`) is now wired for Mach-O `x86_64` and `i386` guests (`tests/mldr/macos/x86guest/prot4k_run.sh`). Flat non-Mach-O test images still bypass `gmem`, split-lock cross-thread atomicity stays single-threaded, and x86_64 `GuestBase` address masking / sandboxing remains open (`PROVENANCE.md`).
- Misaligned locked operations that split a cache line use FEX's dual CAS (`StrictInProcessSplitLocks` is not set), which is not
  atomic across threads. See PROVENANCE.md. The harness runs a single guest thread, so nothing observes it.
- The descriptor and path rules prevent accidents; they are not a sandbox. A guest opens any host path the user may, /dev/tty included, and F_GETPATH on descriptors 0 to 2 returns host paths. The /dev/fd check runs before the open, so a rename in between can defeat it.
- With the working directory in /dev/fd every relative name gives EACCES, `..` too; macOS resolves them.
- A second devfs mount has its own fd directory, which the /dev/fd check does not know.
- A relative symlink opened by inode (/.vol/<dev>/<inode>) is followed from the wrong directory, so one that leads to /dev/fd is not refused.
- A symlink whose directory plus relative target reaches PATH_MAX, a chain of 8 or more links, and a link loop give EACCES; macOS opens the first two (up to its own limit) and gives ELOOP for the loop.
- mmap accepts a dup of descriptors 0 to 2 in any direction: a shared map of a dup of 0 can write a stdin file that the host opened read-write, also after a later mprotect, and a private map of a dup of 1 or 2 reads its file if the host opened it read-write.
- Writing to a dup of descriptor 0, or reading a dup of 1 or 2, gives EBADF even on a read-write terminal; macOS allows it.
- A buffer outside the guest window ends the process with status 70 in read, write, pread, pwrite, fstat and others, where macOS returns EFAULT.
- An exit status above 255, or 70, ends with status 70; macOS keeps the low 8 bits.
- i386 SYSCALL (0F 05) does nothing and raises no fault.
- readv and writev list every 16K page of every iovec: 1024 large overlapping ones can take gigabytes of host memory.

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
