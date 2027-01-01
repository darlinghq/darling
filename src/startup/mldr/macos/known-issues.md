# Known issues: FEX x86 harness (`emu/fex/macos/fex_host.cpp`)

- 4K-over-16K page protection enforcement (`gmem_set_strict(1)`, `fex_mem_emu.h`, `GuardedCodeViews`, `CanReadGuestCode`, `GuestMemAccess`) is now wired for Mach-O `x86_64` and `i386` guests (`tests/mldr/macos/x86guest/prot4k_run.sh`). Flat non-Mach-O test images still bypass `gmem`, split-lock cross-thread atomicity stays single-threaded, and x86_64 `GuestBase` address masking / sandboxing remains open (`PROVENANCE.md`).
- Misaligned locked operations that split a cache line use FEX's dual CAS (`StrictInProcessSplitLocks` is not set), which is not
  atomic across threads. See PROVENANCE.md. The harness runs a single guest thread, so nothing observes it.

# Known issues: Mach layer M0 (`machsrv`, `libsystem_mach.c`)

- machsrv's allowlist is accident prevention, not a security boundary: guest and launcher share one IPC space. The scan in
  `tests/mldr/macos/machlaunch_run.sh` found no send right to the real launchd behind `machsrv --run` (the only send right to a
  message queue is machsrv's), but host libSystem in that process could acquire one later.
- On macOS 26.1 arm64, host libSystem's public `bootstrap_look_up` returned kr 22 for every reply it got behind our bootstrap port,
  also when the body was launchd's own answer sent on by us (`probes/mach/run.sh` E5). In those runs the bootstrap port, the
  destination and the sender were all ours, so which of them it checks is not known. Do not give host libraries in a guest process
  our port as their bootstrap port. The private libSystem's look-up works.
- Services launchd hands out SIGKILL a sender whose reply port is a plain receive port (see PROVENANCE, reply-port kind). Our
  `mach_reply_port` gives such a port, so a guest cannot yet message a proxied service; M1 needs `MPO_REPLY_PORT` reply ports.
- `bootstrap_port` and `mach_task_self_` were not exported in M0 (fixed in M2: exported in `libSystem.tbd` and initialized in `libsystem_dyld.c:libsystem_init()` when running under dyld; M0 launcher unit guests built with `-DLS_UNIT_TEST` still use `task_get_special_port` and `mach_task_self()`).
- `mach_msg` to a kernel object needs a reply port and a receive size (a send-only call returns KERN_INVALID_ARGUMENT), and every
  send costs one extra `mach_port_kobject` round trip to classify the destination.
- Deliberate-kill probes (`MACH_KILLS=1`) leave crash reports in `~/Library/Logs/DiagnosticReports`.

# Known issues: Mach layer M1 (`machsrv` register, check_in, `--lock`)

- No cross-invocation rendezvous: one `machsrv` serves one guest tree, and `--lock FILE` only stops a second helper from starting
  on the same lock file (exit 5). A second `dmac run` cannot find a running helper's table; that needs a name in the real launchd
  or a port hand-over (M4), both of which touch the host namespace.
- The register ok-reply, the error codes (1101, 1102, 1103, 1105) and the check_in reply are ours and were never compared with a real
  launchd (answering a real register changes launchd state). Host public-API clients returned kr 22 for every look-up reply of ours (above),
  so no real client has validated them.
- The register request's service port is read from descriptor 0: descriptor 1 is observed to be the domain port, so 0 is the port by elimination.
- Dead names are purged only when a request arrives (no notification port); an idle table can hold a dead entry until then.
- The job calls (402 to 404, `machsrv.c`): a request whose reply right is null or dead, at the time machsrv reads it, changes
  nothing. A client that dies after machsrv has read a 402, or with the answer queued, still loses the receive right of a declared
  name for the rest of the launch: the right moves with the reply, which then cannot be delivered.
- The job calls: a guest can register machsrv's own port under a name, and that entry never goes away (`m1-vchroot.md` plans to refuse
  it). The table holds 64 names for the whole launch and every unknown 402 takes one. `PER_PID_SERVICE` is refused. An empty name is
  accepted. A descriptor that is not a port gives MIG_BAD_ARGUMENTS where mig's own server gives MIG_TYPE_ERROR (-300); the contract wins.
- `DARLING_HOST_XNU`, which switches on the own-uid arm of `bootstrap_look_up3` in `launchd/liblaunch/libbootstrap.c`, is set nowhere in
  the build yet, only in `tests/mldr/macos/machsrv_job*.sh`. The M1 build of liblaunch must set it, or a privileged look-up of a
  service answered by machsrv is refused.

# Known issues: Mach layer M2 (`libsystem/`, `dyld-port/rt/rt_mach.c`)

- `mach_msg_overwrite` in `dyld-port/rt/rt_mach.c` supports only in-place receive (`!rm || rm == m`) in raw trap `-47` mode; calls supplying a separate receive buffer (`rm && rm != m`) return `KR_NOT_SUPPORTED` (`46`). In `fallback` mode (`darling_mach_ops`), `mach_msg_overwrite` forwards directly to the host `-lSystem` implementation.
- Only the last step of `dyld-port/run.sh` starts its guest through `machsrv` (`MACH_DYLD_ONLY=1 mach_m3.sh`: globals, register, look-up of
  a registered and an allowlisted name, refusal of another); its other guests run without it, and `probes.sh` skips the step.

# Known issues: Mach layer M3 (`libsystem/mach_host_ops.h`, trap `-47` per-OS self-test)

- `dyld-port/rt/rt_mach.c` honors `darling_mach_mode=fallback` when passed via `apple[]`, whereas automatic failover on trap `-47` drift runs in `libsystem/libsystem_mach.c:libsystem_mach_init()` (guest `dyld` only uses `mach_msg` for optional observer notifications and runs before `libsystem_init()`). On a kernel where `-47` breaks in `dyld` itself, invoke the launcher with `GUEST_DARLING_MACH_MSG_MODE=fallback`.
- Host `-lSystem` 7-arg `mach_msg()` handles queue IPC in `fallback` mode, whereas kobject MIG sends (e.g. `3409`) via 7-arg `mach_msg()` still trigger `SIGKILL` (`EXC_GUARD`) on macOS 26.1. `task_get_special_port`, `task_set_special_port`, `semaphore_create`, `semaphore_destroy`, `host_get_special_port`, `host_request_notification`, `mach_port_request_notification`, `mach_make_memory_entry_64`, `thread_policy`, `mach_vm_map`, and `mach_vm_remap` therefore route via dedicated public host function pointers in `darling_mach_ops`; other future kobject MIG routines would similarly need host wrappers if fallback mode is active.
- The fallback table assumes the launcher links host `-lSystem` (which `dyld-port/launch.c` already does) and keeps `g_mach_ops` readable in the shared address space across the `br dyld.entry` handoff.
