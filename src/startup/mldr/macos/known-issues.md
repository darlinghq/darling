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

# Known issues: Mach layer M2 (`libsystem/`, `dyld-port/rt/rt_mach.c`)

- `mach_msg_overwrite` in `dyld-port/rt/rt_mach.c` supports only in-place receive (`!rm || rm == m`) in raw trap `-47` mode; calls supplying a separate receive buffer (`rm && rm != m`) return `KR_NOT_SUPPORTED` (`46`). In `fallback` mode (`darling_mach_ops`), `mach_msg_overwrite` forwards directly to the host `-lSystem` implementation.
- Only the last step of `dyld-port/run.sh` starts its guest through `machsrv` (`MACH_DYLD_ONLY=1 mach_m3.sh`: globals, register, look-up of
  a registered and an allowlisted name, refusal of another); its other guests run without it, and `probes.sh` skips the step.

# Known issues: Mach layer M3 (`libsystem/mach_host_ops.h`, trap `-47` per-OS self-test)

- `dyld-port/rt/rt_mach.c` honors `darling_mach_mode=fallback` when passed via `apple[]`, whereas automatic failover on trap `-47` drift runs in `libsystem/libsystem_mach.c:libsystem_mach_init()` (guest `dyld` only uses `mach_msg` for optional observer notifications and runs before `libsystem_init()`). On a kernel where `-47` breaks in `dyld` itself, invoke the launcher with `GUEST_DARLING_MACH_MSG_MODE=fallback`.
- Host `-lSystem` 7-arg `mach_msg()` handles queue IPC in `fallback` mode, whereas kobject MIG sends (e.g. `3409`) via 7-arg `mach_msg()` still trigger `SIGKILL` (`EXC_GUARD`) on macOS 26.1. `task_get_special_port`, `task_set_special_port`, `semaphore_create`, `semaphore_destroy`, `host_get_special_port`, `host_request_notification`, `mach_port_request_notification`, `mach_make_memory_entry_64`, `thread_policy`, `mach_vm_map`, and `mach_vm_remap` therefore route via dedicated public host function pointers in `darling_mach_ops`; other future kobject MIG routines would similarly need host wrappers if fallback mode is active.
- The fallback table assumes the launcher links host `-lSystem` (which `dyld-port/launch.c` already does) and keeps `g_mach_ops` readable in the shared address space across the `br dyld.entry` handoff.

# Known issues: dmac front end (`dmac/`)

- dmac reads the slices of the engine files once before `execv`; it does not read past the header, so a file that is
  Mach-O with the right arch but broken further in is still the engine's own error, and a file replaced after the read is not caught.
- The engine check compares the cputype only: an arm64e-only or x86_64h-only host tool on a host that cannot run it passes
  and fails in the kernel's exec.
- `dmac run --prefix` does not empty the registered Mach ports before the `execv` yet, and has no status 73 for a port that is left;
  `handoff` in `dmac.c` is where that step goes. Until then a port registered in dmac's own process would reach the engine.
- The second name of the home folder comes from `fcntl F_GETPATH_NOFIRMLINK`. Where that fcntl is not supported only the name `realpath` gives is walked; any other failure of it, or of a `stat` on a folder above home, refuses the prefix.
- The home check of `--prefix` asks the account database in dmac's own process (`getpwuid_r`, retried with a larger buffer on ERANGE up to 1 MiB); that is safe there because the
  `execv` gives the engine a new address space, and it is the only host account call dmac makes itself (`pfx_read_host_account` forks).
  Without an account only `HOME` and the prefix's own account files decide (README). A start below machsrv was not tried.
- `dmac run --prefix` is refused with a real or effective uid of 0 (for instance under sudo); plain `--root` is not. A `HOME` that names a file (also `/dev/null`) refuses every prefix ("cannot open the home folder"), while a `HOME` below a file counts as no home.
- `dmac` resolves the prefix once and `pfx_prepare` and the engine open it by name again, so a folder of its path that another process of the same user replaces by a link in between is not caught. "dmac has one thread until the execv" follows from the code, which starts none; it was not measured. The read-only rows of `prefix_start.sh` need a user the file modes bind, so the script prints a SKIP line and ends when run as root.
- A guest can exit 64 to 69, 71 or 72 like dmac does; only the `dmac:` stderr prefix tells them apart.
- dmac and the engine each parse the fat header. A file dmac accepts and an engine rejects fails loud with the
  engine's own status (66 or 70 from the engine, not from dmac).
- `fex/macos/mkguest.py` builds an x86_64 Mach-O for hello only, so `run.sh` checks engine status passthrough with
  the i386 exit 3 guest and the arm64 exit 7 and 3 guests.
- `libsys.sh` reuses the guests the arch harnesses build and does not build them itself; run `inputs.sh` first.
  Its `libc` rows leave out the pty tests of `*_libc.sh` and the errno guards of `x86_64_libc.sh`, and run ppc under
  the engine's default core only (`ppc_libc.sh` runs all three).
  Its `hello` rows have no host build (x86_64 `hello_ref` needs Rosetta), so their stdout is checked against the
  harnesses' literal text.
- `multidylib.sh` reuses the guests of the `*_multidylib.sh` and `mach_m6.sh` harnesses in the same way. The order of
  `--dylib` options has no effect a guest can see (the engines look a mapping up by name), so only `argv_test.sh`
  checks it. The `--vchroot` row has no host build: its stdout is compared with what `mach_m6.sh` recorded.
- dmac checks the `--dylib` specs only for what both engines refuse; a host file that does not exist or cannot be read
  is still the engine's status 70. The count limit (8) is copied from the engines, not shared: `argv_test.sh` compares it.
  The same goes for `--alarm` values the engines refuse (0, over 3600, not a number): their status 70, not dmac's 64.
- `corpora.sh` takes its fixture from the `make_fixtures` function in each `*_cli_corpus.sh`; if that is renamed the
  arch FAILs. It does not run their `gdir_guards` mode, which has no host reference, and does
  not check that the ppc JIT rows translated a block, as `ppc_cli_corpus.sh` does.
- `inputs.sh` runs whole harnesses, mutation probes included, one after the other: allow tens of minutes on a first run.
- `diff.sh` does not compare stderr beyond the engine banner (engines print run-specific lines), directory sizes,
  access or change times, or the attribute `com.apple.provenance` (macOS adds it to every file a process creates, and
  re-adds it when it is removed; the other attributes appear only if a program sets them); a guest that differs only
  there passes. Flags are compared only when user-settable (`nodump`, `uchg`, `uappnd`, `opaque`, `hidden`): the
  system sets `compressed`, `tracked`, `datavault` and every `SF_*` flag on its own. A file's content digest covers its
  non-zero 1 MiB blocks, so a hole and written zeros compare equal, as they read equal.
- Modification times are compared only where a program set them explicitly, which `difftree.py` decides by a
  snapshot taken after the fixture copy: an entry the run changed whose time lies more than 5 s outside the run's span
  (start of the run to its end) is listed with its time in nanoseconds. A guest that sets a time within 5 s of that
  span, at either end (for example `touch` with no argument, or a `utimes` call naming the current time), is not
  seen, and a guest that sets a time relative to now (an hour ago) fails against itself, since the value differs
  between two runs. A file or symlink from the fixture whose time changed without that is listed as "mtime changed"
  without a value, so a guest that should restore the old time (`cp -p`, `rsync -t`) and does not is a difference.
  Every entry of the fixture copy is given its own fixed old time first (`difftree.py --age`: from 2001, a whole second plus
  a fixed odd fraction, so a program that drops or rounds the fraction is seen; files before directories; a fixture entry with
  `uchg` or `uappnd` stops the setup with a message, as its time cannot be set), so a time a guest copies from one entry to another (`cp -p`, `mv`, a `utimes` with the
  seconds of another file) is the same value in every run and is listed with it, and copying the time of the wrong entry,
  or only its whole seconds, is a difference. A guest sees those times, not the fixture's own. The time of a
  directory is compared only when set explicitly, like a file's, not when entries were added or removed (the entries show
  that). Access times, including one a guest sets with `utimes`, are never compared.
- Not compared at all: ACLs (`chmod +a`; `listxattr` does not show them), owner and group, and the creation time.
- Hardlinks are compared per group inside the tree, and the number of names a file has outside the tree (its link
  count minus the names inside) is listed when above 0, so a guest that links a file out of the tree, or fails to,
  is a difference; where the outside name points is not compared. A fixture copy has one name per file. Only the
  `work` dir is removed between runs, so a name a guest links outside it (`ln x ../o`) still exists in the next run
  and a guest that does not remove it first fails there with "File exists", on both sides.
- A file the tool cannot read (mode 000) is listed with its size and mode, and its content and attributes as
  "unreadable": two trees that differ only in those compare equal.
- The harness removes what a run left with `difftree.py --clean` before `rm -rf -x` (`wipe.sh`; macOS `rm`, no fallback;
  no `chmod -R` anywhere, as it changes the mode of a hard-linked file outside too). The clean works on directory
  descriptors, follows no link, refuses a root that is a symlink (with or without a trailing slash) or ends in `.`, gives
  u+rwx to directories only and clears only `uchg` and `uappnd`, on files whose every name is inside the work dir (a
  mode-000 file too: its flags are cleared by name from inside its directory). A mount point inside the tree ends it with
  status 2, before it has changed anything it could read, and `wipe_dir` then removes nothing; it goes on after status 0
  and 3 (done, entries named on stderr) only. It reports on stderr, and leaves alone, a file with those flags that also has
  a name outside, and a directory whose ACL denies its owner (`chmod -N` would be needed on a path, which a descriptor walk
  does not use); the next run then fails with "cannot remove the last run's work dir", and those few entries need
  `chflags nouchg` or `chmod -N` by hand. One gap is left: an unreadable directory gets its mode changed by name after its
  identity was checked, so a process that swaps another folder in within those two calls gets that folder's mode changed;
  the guests are normally finished when the clean runs (diff.sh waits for the guest, not for a background process it left). A guest that replaces its work dir by a symlink makes every later case of
  the script fail at the wipe (loudly, and nothing outside changes).
- `libsys.sh` runs `libc_misc`, `wcsort` and `printf_conf` of `dyld-port/libc.sh`'s six arm64 programs. It leaves out
  `tty_probe` (needs a pty), `strerr_probe` (checks our own table, not a host diff) and `malloc_stress` (libc.sh's own
  row covers it).
- Bundles: `Info.plist` files are read as UTF-8 XML (a byte order mark is allowed) or as `bplist00`. UTF-16 files
  (XML or not), other binary versions (`bplist15`, ...), a binary key or name of type 0x7 (UTF-8), CDATA sections and
  DOCTYPE internal subsets are refused (71). The XML reader checks the structure it uses (root,
  top-level dict, matched tags in skipped values) and is lax elsewhere: character references to non-characters,
  attributes and stray declarations inside the document are accepted. The binary reader checks the trailer, the
  top-level dict and the objects it reads (its keys and the name); values of other keys are never parsed, and the
  offset table is not checked for entries it does not use. Only `CFBundleExecutable` is used: no
  `LSArchitecturePriority`, `LSMinimumSystemVersion`, `NSPrincipalClass`, or LaunchServices behaviour, and nothing
  GUI-specific.
- `ci.sh` is a local runner, not a GitHub workflow: no hosted macOS runner has the engines, the ld64 toolchain and
  the guest builds it needs.
- On an x86_64 host dmac refuses arm64 guests (they need a dynarmic host) and i386 guests with 67, and x86_64 guests
  need an x86_64 build of the guest dyld, which `dyld-port/run.sh` does not make: if an arm64 one is left there dmac
  refuses it with 67 (`dyld X: contains arm64, needs x86_64`). There the engine rows SKIP with that
  reason, except ppc, which runs if an x86_64 `ppcg_host` exists. The x86_64-host dmac was tested under Rosetta 2 with
  stub engines, not on an Intel Mac.
- The black rows that name engines stay tied to them: `run.sh` and `bundle.sh` compare the `fex_host` / `ppcg_host`
  banner between the direct and the dmac run, and `run.sh` checks `rosetta_translated=0`.
- Not run: 68k (refused by design) and hardened or quarantined downloaded binaries.
- The guest alarm default of 10 s (status 70) belongs to `fex_host` and `ppcg_host`; dmac forwards `--alarm` only.
