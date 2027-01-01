# libdarlinghost known issues

- Exact port-count equality across connect/teardown stress holds on arm64, native and ASan. Under Rosetta 2 (x86_64
  host build on an arm64 Mac) the provider's port count wobbles by up to 4, with no trend over 12000 cycles, so the
  provider stress checks only bound its growth there. Cause: the port of an exited thread stays behind as a dead name until
  a later thread is created (12 threads created and joined leave 12 dead names, unchanged after 3 s; arm64 leaves none).
  To re-check on an Intel host when one is available.
  arm64 counts dead names exactly, so a real leak of ours, for example a guest port the provider never releases, is caught there (planted in
  mutate_region.sh as provider-guest-port-kept). A dispatch worker that makes Mach calls also keeps a reply port of its own while it lives in the pool,
  a receive right that never had a send right made from it, on both architectures: a count taken when such a worker starts or ends between two readings can be
  one over, so a red row is repeated alone before it counts.
- Interim launcher: until the base's machsrv has `--also`, `dh-run` hosts machsrv through its library (the
  test/seed_service.c pattern), because plain machsrv refuses check-in for an undeclared name.
- The host libSystem's bootstrap_check_in/bootstrap_look_up get kr 22 back from machsrv (src/startup/mldr/macos
  known-issues). The provider and the host-side client therefore use the raw messages in provider/dh_bootstrap_raw.c.
- A provider restart invalidates every running guest.
- The provider runs with the Mac's own bootstrap port (VideoToolbox, AppKit and CoreAudio do not work behind machsrv, and an allowlist does not
  help: their bootstrap client does not accept machsrv's replies). So it has the rights of any program of the user: it can reach every service
  the user can, and a guest that takes the provider over through a bug gets more than it had when machsrv held the provider in. The guest is
  unchanged: it has machsrv only. machsrv's port reaches the provider as a registered port, only around its spawn (dh-run) and until its
  check-in (dh_regport.h). The provider starts with a fixed PATH, HOME and TMPDIR of the user account (not the caller's), a short list of other names, only the descriptors 0, 1 and 2, stdin from /dev/null and / as working directory (dh-run), never a DYLD variable or a service name. A sandbox profile for the provider is later work. The provider parses data a guest controls, which is why this counts. When dh-run itself is started as a command of machsrv, its provider gets that machsrv's port as its bootstrap port, not the Mac's, as before (dh-run's own service port is another port, so the provider accepts it); VideoToolbox, AppKit and CoreAudio then do not work in it.
- The provider's port names at its start are 12 on arm64 and 19 under Rosetta (16 before the change): Rosetta gives every program 3 more with
  the Mac's bootstrap port.
- A guest that floods the provider with malformed messages loses its connection, but it can connect again, and it can flood the service port,
  where there is no connection to end. Both slow down other guests' calls and, more so, their connects; nothing stops them.
- A region that is destroyed while a guest still has it mapped leaves its bytes in memory, held by the guest: the bytes leave the account of the
  channel, but the provider's cap does not bound them. They are the guest's own footprint in the end.
- A guest can change the cache mode of the whole memory object behind a writable entry; the provider's accesses to guest-writable memory are aligned
  loads and stores only (dh_shared.h, dh_ring.h), and a read-only entry protects only if the guest has no writable entry of the same region
  (provider/dh_region.h). dh_bell_target_ok (doorbell ports that are kernel objects) is measured only on macOS 26.1, arm64 and under Rosetta: if
  mach_port_kobject fails on another version, every doorbell port is refused and the provider logs it once.
- A provider built with ThreadSanitizer can die with SIGSEGV inside the sanitizer (MetaMap::AllocBlock, from a calloc) after dh_region memory was
  unmapped with mach_vm_deallocate, which TSan does not see: 17 of 84 runs of the window tests, none of 60 when the region is not unmapped. A
  small reproduction (a region created, written by two threads, destroyed, then callocs, 1600 rounds) did not die, so the unmapping was not
  changed. Run the client under TSan against a plain provider.
- dh-run is a test host: it ends with its direct guest, returns that status, and reaps the provider. A program that the guest started and that
  outlives it loses its provider: measured, dh-run returned the guest's status 7 after 0.4 s, and the survivor's PING and CONNECT then both got
  DH_E_PROVIDER_GONE (-11), nothing was left running. That is the rule, not a fault: a program that outlives its launcher keeps the provider only
  with the later launcher, whose machsrv outlives it (README.md, condition c). Cases: tests/h0_bootstrap.sh, two guests under one direct guest.

- fork: the library resets its tables in a child by pid (a pid cannot be compared with a parent's that is gone). A grandchild that gets the pid of the FIRST owner of the
  tables, when the process between never used the library, is not reset and works on the old tables; that needs the first owner to be dead and the pid counter to wrap.
  In a native guest the child can dh_connect anew only when libSystem's fork refreshes mach_task_self_ and bootstrap_port; the private libSystem has no fork yet (measured
  with a raw system call: the parent's handles are DH_E_HANDLE in the child, dh_connect gives DH_E_PROVIDER until both names are the child's own).
- The limits per client process (64 channels, a quarter of the memory cap and a kind's own maximum) count a process by its pid and
  pidversion. A guest that runs many processes can still use up the totals, 256 channels and the memory cap, and starve the others. A process
  that execs gets a new pidversion and a fork is a new pid, so the count starts again while the old channels are still closing: one pid can hold
  64 channels and its share of memory per exec for as long as they close slowly, and the limit does not hold one guest to its share.
- Audio: the engine of a device channel is made on a serial start queue of the provider (dha_start, the reply is held), not on the control queue, so that the 10 to
  220 ms CoreAudio needs (measured muted on the real device: first open 200 to 220 ms, later ones 3 to 150 ms, of which device_info 140 ms at first and 1 to 4
  ms later, create 10 to 55 ms) hold no other client, also no window or decoder. Starts run one at a time. If CoreAudio hangs in one, the starts behind it wait:
  their clients get DH_E_TIMEOUT from their own call after 10 s and destroy the channel, which cancels the start; the hung one keeps its channel (and a
  thread of the queue) until the process ends. At most 64 starts are held at once (DH_E_LIMIT above). The ring is sized from the device period of the last start
  seen; if the device changed and the ring is too small, the client opens once more.
- Audio: a provider killed while a device channel plays is noticed by a blocked dh_audio_write within 97 to 109 ms (one 100 ms slice of dh_cchan_wait,
  offscreen 11 to 20 ms); under heavy load it took up to 400 ms, which is the bound the tests use.
- Audio: a per-process limit of audio channels is not there yet; one process may take all 32 of a connection and 8 connections.

## A kernel object of a kind without a name passes the port checks

`dh_bell_target_ok` (doorbells and the client port of CONNECT) refuses the kernel objects that the SDK names: a send to one kills the sender with EXC_GUARD. On this macOS every plain port gives the kind -1 (IPC_OTYPE_UNKNOWN), our own, launchd's and the window server's, and mach_port_kobject_description does not separate them, so -1 has to pass; a kernel object of a kind that has no name would pass too. No such port is known today; the five that guests can make (memory entry, semaphore, host, task name, clock) are refused and have cases (tests/h0_bootstrap.sh, tests/h0_provider_test.c, tests/region_test.c).

## The provider's log: a reader that never reads costs lines, not time

stderr is a pipe under some launchers, and a guest inherits it and can fill it itself. A write to a full pipe waits until someone reads. So no line of the provider is written by a thread that serves guests: `dh_log` (`provider/dh_log.h`) formats the line into 512 bytes (control characters become ?, a longer line is cut and marked) and puts it in a queue of 256 lines, and one thread of its own writes them, and only that thread can wait. A full queue drops the line and counts it; the writer says "N log lines lost" at the place where they were lost; it sleeps while nothing is to write, and a guest that sets O_NONBLOCK on the shared stderr only makes it wait with poll. The functions may be called from any thread and under any lock, never wait, and must not be called from a real-time audio callback, a signal handler or a forked child before exec.

The lines a guest can cause at will (teardown, refused or bad rights, late reply, a message to the service port that is no driver's) go through `dh_log_guest`: a burst of 100 lines, then 1 a second, the rest counted and reported as "N messages of guests not logged" within about a second, also if the flood stops. A policy disconnect has a small bucket of its own (10 lines), so one guest's flood does not hide another's disconnect. At the end (the launcher gone and no connection left) the provider waits for the writer at most 0.5 s and then ends with `_exit`, so a full pipe delays the end by half a second and loses its last lines. The count of dropped guest lines is written by the flush at the end too. Lines before the service starts (usage, startup errors) are written directly.

Measured (h0.sh, "pipe" and "pipeend"): stderr filled by the test itself, a second guest connects and is answered, 3000 messages to the service port do not stop it, the count comes out once the pipe is read, and a provider without a parent ends within 2 s. Without the queue (plant `writes-directly` in `tests/mutate_log.sh`) the unit cases do not finish. A side effect: in a long busy run a teardown line can be missing from the log; tests that count log lines start the test provider with `--test-log-burst N` (only with `--test`), and the stress cycles of h0_provider_test.c count connections in the stats, not teardown lines.

A request on a connection with kept closes can take up to its limit twice: once waiting until the kept closes are sent, once for its own answer. An open sent right behind closes that are still running can be refused with DH_E_LIMIT, because the provider has not yet run them; the caller tries again. One narrow gap remains: when another thread has seen the recovery between a call's own limit and its PING, the call does not mark and may report DH_E_TIMEOUT for a request that ran.

A request that timed out asks the provider with a PING and waits 100 ms for the answer (`PING_MS`). On a machine under heavy load a living provider can miss that. The connection then counts as hanging, and requests return DH_E_TIMEOUT at once, until the answer is there: the next call or `dh_conn_recoveries` sees it, and nothing has to be reset.

## dh-run as a command of machsrv

dh-run started as a command of machsrv gives its provider machsrv's bootstrap port, not the Mac's, as before: CoreAudio then sees no device and the audio device
channel and dh_audio_get_device report none. Start dh-run from the Mac's own shell for a device.
