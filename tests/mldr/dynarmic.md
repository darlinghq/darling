# Dynarmic backend checks

Use an x86-64 Linux host with Clang, Boost headers, and the host fmt CMake
package. Initialize the pinned Darling Dynarmic submodule and its dependencies.
CMake uses the checked-out sources and installed packages without downloading
dependencies.

```sh
git submodule update --init --recursive src/external/dynarmic
cmake -S . -B build -DWITH_DYNARMIC=ON -DDYNARMIC_USE_BUNDLED_EXTERNALS=ON
cmake --build build --target mldr mldr_dynarmic_test mldr_rpc_arch_test
ctest --test-dir build -R 'mldr_(dynarmic|rpc_arch)$' --output-on-failure
```

With this build installed, cross-assemble and statically link the smoke fixture
using Clang and Darling's cctools `ld64`. Sign it using the build's
`adhoc-sign`, then launch it from an isolated Darling prefix.

```sh
clang -target arm64-apple-macos11 -c tests/mldr/dynarmic-guest.S -o dynarmic-guest.o
"$ld64" -arch arm64 -static -e _start -platform_version macos 11.0 11.0 \
  -o dynarmic-guest dynarmic-guest.o
"$adhoc_sign" ./dynarmic-guest
darling shell "/Volumes/SystemRoot$PWD/dynarmic-guest"
```

Expect exit status 42. The fixture checks the static ARM64 argument stack,
executes the ARM64 YIELD, SEVL and WFE hints and a guest exclusive load and store,
and exits through Darwin's ARM64 BSD trap ABI. A build with Dynarmic disabled
rejects the ARM64 executable.

Use the same assembly, link and launch commands with `dynarmic-vm-guest.S`
to exercise Linux AArch64 `mmap`, `mprotect` and `munmap`. Expect exit status
43. This program executes two versions of generated code at the same address.
The `mldr_arm64_vm` CTest checks partial changes and verifies that guest VM
operations preserve host mappings.

`dynarmic-process-vm-guest.S` copies guest memory within the process with
Linux AArch64 `process_vm_readv` and `process_vm_writev`, including a partial
copy and inaccessible addresses. Expect exit status 61.

`dynarmic-linux-syscalls-guest.c` is a freestanding program that calls Linux
AArch64 system calls of each kind the backend forwards: extended attributes,
`statx`, vectored and zero-copy I/O, `pselect6`, `epoll_pwait2`, fcntl locks
and ioctl requests, inotify, timer descriptors and POSIX timers, identity,
limits and scheduling, memory locking, `mincore` and `mremap`, System V shared
memory, semaphores and messages, `sendmmsg` and `recvmmsg`, a new process with
`clone` and `waitid`, `rt_sigtimedwait`, and the calls that fail by design. Compile it with
`clang -target arm64-apple-macos11 -ffreestanding -fno-builtin -nostdlib -O1 -c`,
link it with `"$ld64" -arch arm64 -static -e __start -platform_version macos 11.0 11.0`,
sign it and run it from the prefix. Expect `PASS` and status 0; it exits with
the number of the first failed check otherwise.

## Dynamic startup

Build Darling's `system_loader` and `libSystem.B.dylib` with
`-DDARLING_ARCHS=arm64 -DDARLING_SKIP_EMPTY_SLICES=ON`. The test prefix must
provide the ARM64 dyld at `/usr/lib/dyld` and the ARM64 slices of libSystem and
its dependencies at their install names. Keep the native slices in a prefix
that also runs the x86-64 launcher and services.

Assemble `dynarmic-dyld-guest.S` with the same Clang target. Use the normal
dynamic link with `ld64 -arch arm64 -e _main -platform_version macos 11.0
11.0` and the ARM64 `libSystem.B.dylib` and re-exports. Sign the executable
with `adhoc-sign`, then launch it through `darling shell` as above. Expect
exit status 44. The program calls libSystem's `getpid` after Apple dyld
resolves the import.

## Spawn process groups and sessions

Build `dynarmic-spawn-session-guest.c` for ARM64 with the iPhone Simulator SDK,
sign it, and launch it by its absolute path through the same Darling prefix.
It spawns itself once with `POSIX_SPAWN_SETPGROUP` and once with
`POSIX_SPAWN_SETSID`. Expect exit status 0. Both children should become group
leaders. The first inherits the parent's session and the second creates a new
session. The parent stays in its original group and session.

## Guest pthreads

Assemble and link `dynarmic-pthread-guest.S` using the dynamic smoke commands
above, sign it, and launch it through `darling shell`. Expect exit status 46.
The program creates and joins a pthread. The worker checks its own
`pthread_self` against its ARM64 read-only thread pointer and returns a value
to the parent.

The ordinary pthread path requires Linux `futex_waitv`. The current backend
supports caller-allocated pthread objects. Workqueues, signal delivery, and
general ELF symbol calls require further support.

## arm64e programs

The emulated CPU has pointer authentication with its address keys off, and mldr
tells dyld so with `ptrauth_disabled=1` in the apple vector: signed pointers in
an arm64e image stay plain, and `blraa`, `retaa`, `ldraa` and the like work as
`blr`, `ret` and `ldr`. An arm64 program can load a library that only has an
arm64e slice for the same reason. `test_pointer_authentication` in `dynarmic.c` covers the
instructions, `arm64e-callbacks/` and `../dyld/arm64e-dlsym/` whole programs
(both need an SDK with arm64e slices to build).

## Guest signals

Assemble and link `dynarmic-signal-guest.S` using the static smoke commands
above. The guest installs Linux ARM64 signal actions, handles SIGUSR1 and a
synchronous breakpoint on an alternate stack, and receives two instances of
a masked realtime signal after unblocking it. The handlers edit the saved
general register state and resume through `rt_sigreturn`. Expect status 47.

Assemble and link `dynarmic-darwin-signal-guest.S` using the dynamic smoke
commands. With an ARM64 libSystem and a darlingserver that supports ARM64
Mach thread state, it installs a Darwin SIGUSR1 handler and calls `raise`.
The handler observes the Darwin signal number and returns to the guest.
Expect status 48. This exercises the libsystem_kernel signal path and the
server exchange of ARM64 thread and NEON state.

Assemble and link `dynarmic-interval-timer-guest.S` using the static smoke
commands. The guest checks invalid timer pointers, arms a one-shot real timer,
receives SIGALRM, and queries the expired timer. Expect status 56.

Use the static smoke commands with `dynarmic-sigsuspend-guest.S` to test
signal delivery during a mask change. It checks pending SIGUSR1, timer-driven
SIGALRM, and the original mask in both the handler frame and the resumed guest.
Expect status 57.

`dynarmic-single-step-guest.c` is built like `dynarmic-linux-syscalls-guest.c`.
It steps through code the way darlingserver asks for it when a debugger sets
`MDSCR_EL1.SS`: a signal handler returns with PSTATE.SS (bit 21) in the saved
`pstate`, one instruction runs, and SIGTRAP with `TRAP_TRACE` follows. It checks
the address after each step over an ordinary instruction, a branch, a load and
a system call, and that a breakpoint and a faulting load do not count as a step.
Prints `PASS` and exits 0, or exits with the number of the failed check.

`dynarmic-debug-registers-guest.c` is built the same way and reports the same
way. It arms breakpoint and watchpoint registers as darlingserver does for
`ARM_DEBUG_STATE64`: a signal handler returns with bit 27 in the saved `pstate`
and the registers in a record of Darling's own. While they are armed, the thread
runs one instruction at a time and its accesses are compared before each one
(about 0.05 microseconds per instruction). Memory that system calls read or
write is not compared, and neither is anything while SIGTRAP is blocked. A signal
handler starts without the registers; darling-xnu gives them back to the handlers
of the program. The guest test also runs `LDAXR`/`STLXR` loops and `CASAL`: a loop
on memory that isn't watched ends as usual, but one whose lock word is watched
starts again after every hit until the register is disarmed, because the return
from the exception loses the exclusive state, as `ERET` does on a processor. The
same goes for a debugger that single-steps every instruction of such a loop.

The probes cover delivery at guest execution boundaries and return from
handlers. Guest syscall restart behavior under signals and other realtime
signal APIs are outside these probes.

Use the static smoke commands with `dynarmic-getcpu-guest.S` to check that
the guest sees CPU zero and NUMA node zero. Start Darling on an available
nonzero host CPU with `taskset -c` to exercise the distinction. Expect
status 51.

For hardware capabilities, compile `dynarmic-hwcaps-guest.c` for ARM64 and link
it against the ARM64 libSystem as in the dynamic smoke test. The guest checks
that Darwin reports FP, NEON and the optional instructions the translator
implements (CRC32, the ARMv8.1 atomics, AES, PMULL, SHA1 and SHA256), and none
that it lacks or that only the x86-64 host has. Expect status 0.

`dynarmic-timebase-guest.c` is built like `dynarmic-hwcaps-guest.c`. It checks
that the commpage lets user space read the timebase counter with no offset,
that the counter runs at 24 MHz with the 125/3 timebase, that
`mach_absolute_time()` is the counter, that it keeps the rate of the wall clock,
and that `mach_wait_until()` does not return before its deadline. Prints
`PASS` and exits 0, or exits with the number of the failed check.

`dynarmic-fault-access-guest.c` is built like `dynarmic-hwcaps-guest.c`. It
loads from and stores to an inaccessible page with every access size, also with
the acquire, release, exclusive and atomic instructions. The signal handler
makes the page accessible, and the instruction is made again. The test checks
that each one faults once and that the other registers and the flags keep their
values, also while a timer interrupts all the time. Prints `PASS` and exits 0.
With the ARM64 slices enabled, ctest runs it as `dynarmic_fault_access_arm64`.

`dyld-lazy-bind-at-launch.c` is built like `dynarmic-hwcaps-guest.c`, for
arm64 macOS 11, which links it with dyld info and lazy pointers rather than
chained fixups. It checks that dyld bound every lazy pointer of the program
before `main` (none still leads to the stub helper), then calls the functions
behind them. Prints `PASS` and exits 0; exits 1 if a lazy pointer was not bound
at launch, 2 if the program has no lazy pointers (it was linked with chained
fixups), 3 if a call gave a wrong result.

`dyld-system-library-slots.c` is built like `dynarmic-hwcaps-guest.c`. It
runs itself twice: one child loads CoreFoundation and then libobjc, the other
Foundation, so that the libraries are loaded in a different order. Each child
prints where libobjc, libsystem_kernel, libsystem_c, libsystem_pthread and
CoreFoundation are; the parent checks that both saw them at the same
addresses, as dyld gives each system library a slot from its install name
(ahead-of-time translations are made for those addresses). Prints `PASS` and
exits 0, 1 if an address differs, 2 if a child failed.

Assemble and link `dynarmic-gettimeofday-guest.S` using the static smoke
commands. It checks wall-clock time, the optional timezone result pointer,
and rejection of an unmapped output. Expect status 59.

## Files, descriptors and sockets

Compile `dynarmic-file-syscalls-guest.c` for ARM64 with the macOS SDK headers,
link it against the ARM64 libSystem as in the dynamic smoke test, sign it, and
run it from a writable directory such as `/tmp`. It creates, renames, links,
truncates, changes the mode, owner and times of, and removes files and
directories, makes a FIFO, reads file system statistics, changes directory,
sleeps, polls, and exchanges data over a bound and accepted UNIX stream socket
with socket options. Expect `PASS` and status 0. The same source built for
x86_64 passes too.

## Mach RPC replies

Assemble and link `dynarmic-sendto-guest.S` using the static smoke commands.
Launch it through Darling with a connected UNIX datagram socket as standard
output. Expect one datagram containing `ARM64 sendto` and exit status 58.
The guest also checks an unmapped payload pointer and an oversized address.

## GCD workqueues

Assemble and link `dynarmic-workqueue-guest.S` using the dynamic smoke
commands. The guest submits a GCD job to the global queue, waits on a
dispatch semaphore, and checks that the callback ran on a worker thread.
Expect status 50.

## Futex waits and wakes

Compile `dynarmic-futex-guest.c` for ARM64 as a freestanding object, link it
statically with `ld64` and sign it:

```sh
clang -target arm64-apple-macos11 -ffreestanding -fno-builtin -nostdlib -O1 \
  -c tests/mldr/dynarmic-futex-guest.c -o dynarmic-futex-guest.o
"$ld64" -arch arm64 -static -e __start -platform_version macos 11.0 11.0 \
  -o dynarmic-futex-guest dynarmic-futex-guest.o
"$adhoc_sign" ./dynarmic-futex-guest
darling shell "/Volumes/SystemRoot$PWD/dynarmic-futex-guest"
```

Expect `PASS` and exit status 0. A failing check exits with its number. The
program checks Linux AArch64 `futex` in the forms Darling's libsystem_kernel
uses for its thread waits:
- `FUTEX_WAIT_BITSET` with a changed word, with absolute deadlines on
  `CLOCK_MONOTONIC` and (with `FUTEX_CLOCK_REALTIME`) `CLOCK_REALTIME`, private
  and shared, and with a deadline that has passed.
- `FUTEX_WAKE_BITSET`.
- The `EINVAL` of an empty bit set or a malformed timeout, and the `ENOSYS` of
  `FUTEX_CLOCK_REALTIME` on a wake.
- The relative timeout of `FUTEX_WAIT`.
- Signal handlers with `SA_RESTART`: they end a wait with a timeout (`EINTR`),
  and one without starts again.

## Host functions by name

Build `dynarmic-cgl-strings-guest.c` for ARM64 against the macOS SDK with
`-framework OpenGL`, sign it, and run it in a prefix with host GL. Expect
`PASS`, or `SKIP` when no CGL context can be made. OpenGL.framework asks the
host's context for its version, shading language version and extensions
through the functions `eglGetProcAddress` gives. The ARM64 code calls them
through pointers, so each function is called by the description of the
function it was asked for by name, and a string it returns in host memory the
guest cannot see reaches the guest as a copy.

## Direct guest memory

Guest addresses are host addresses, and each guest mapping carries its guest
protections on the host (a page the guest may only execute is also readable,
because instructions are fetched as data). So translated loads and stores go
to host memory directly: the backend sets Dynarmic's `fastmem_pointer` to 0
over the 47-bit x86-64 user address space. An access the host refuses
(unmapped, protected, non-canonical or tagged) faults in translated code.
Dynarmic's fault handler then makes that access call the VM callbacks, which
check the guest mapping and report the guest fault, and retranslates the
block so the access always calls back from then on. This also covers a load
or store that races with an unmap or protection change in another thread: it
either completes before the change or faults after it, as on hardware.
Exclusive loads and stores (`LDXR`, `STXR` and their kin) access memory
directly as well, under the exclusive monitor's lock, and are retranslated
the same way when they fault. LSE atomics (`LDADD`, `SWP`, `CAS`, `CASP` and
the rest) are locked host instructions on guest memory; one the host refuses
restarts at the atomic instruction, which is retranslated to use the
compare-exchange callback. Instruction fetches still use the callbacks.

The loader installs its host `SIGSEGV` and `SIGBUS` handlers before the first
CPU exists and keeps them. Dynarmic's handler runs first and passes on every
signal that is not a fault in translated code. The guest's actions for these
two signals stay in the loader, and the host never blocks them, because the
kernel kills a thread that faults while the signal is blocked.

Set `DARLING_ARM64_DIRECT_MEMORY=0` in a program's environment to send every
access through the callbacks again (the loader reads it once, at start).

The `mldr_dynarmic` CTest covers direct loads and stores, exclusive loads
and stores, faults on
inaccessible, read-only, unmapped and tagged addresses, atomics on them,
unmaps and protection changes racing with another CPU's loop, a `SIGSEGV` sent
while translated code runs, and instruction cache invalidation across CPUs.

Build the following guests like `dynarmic-hwcaps-guest.c`, as dynamic ARM64
programs against the ARM64 libSystem, sign them and run them through
`darling shell`. Each prints `PASS` and exits 0, or exits with the number of
the first failed check.

- `dynarmic-memory-race-guest.c`: four threads read and write words in 16
  pages while another thread unmaps, replaces and re-protects them for three
  seconds. Every refused access must arrive as `SIGSEGV` or `SIGBUS` at an
  address in those pages, and the handler resumes the thread.
- `dynarmic-smc-guest.c`: rewrites a function and calls it after
  `sys_icache_invalidate`, after an `mprotect` from writable to executable,
  and after another thread rewrote and invalidated it.
- `dynarmic-exclusive-guest.c`: six threads add to counters with
  `LDXR`/`STXR` and `LDADD`, and take a spinlock (`LDAXR`/`STXR`, `STLR`)
  around plain increments. The totals must be exact.
- `dynarmic-litmus-guest.c`: memory-ordering litmus tests with eight
  threads: store buffering with `DMB ISH` and with sequentially consistent
  accesses, message passing with release/acquire, release/`LDAPR` and
  `DMB ISHST`/`DMB ISHLD` (the forbidden outcomes must not occur), and
  counters updated with atomic adds, compare-and-swap loops, a test-and-set
  lock and a pthread mutex (the totals must be exact). Build it twice, with
  `-mcpu=apple-m1` (LSE atomics) and with `-mcpu=generic+rcpc` (exclusive
  loops). An optional argument sets the iterations (100000). The store buffering
  line without barriers counts outcomes the architecture allows; a nonzero
  count shows that the test can see reordering on the host.

`dynarmic-atomicbench-guest.c` times atomic updates: each of 1, 2, 4 and 8
threads updates a counter of its own (on a cache line of its own) with an
`LDXR`/`STXR` loop, `CASAL` and `LDADD`, and the time per operation is
printed for each thread count. Uncontended counters should not get much
slower with more threads; the totals must be exact.

`dynarmic-membench-guest.c` times memory-bound code (filling and summing an
array, copying bytes and measuring a string, a bytecode interpreter). Compare
a run with `DARLING_ARM64_DIRECT_MEMORY=0` against a default run; the
checksum line must match.

## Shared translations

With direct guest memory, the CPUs of a process share one translation cache
(512 MiB of address space, used only as code fills it): a block is translated once
for every thread, and a new thread costs little more than its registers.
Each CPU keeps its own registers, return stack buffer, block lookup cache and
exclusive monitor slot; translated code reaches them, `TPIDR_EL0` and
`TPIDRRO_EL0` through the running CPU's state. The fast dispatch table is
shared, and its entries are read and written atomically. Instruction cache
maintenance, an unmap and a protection change unlink the blocks in the range
for all threads at once, and every thread forgets its return stack buffer
and lookup cache before it next uses them.

Shared code is never freed while a thread could be running it. When a
translation leaves the cache nearly full, that CPU stops every CPU of the
process, waits until none runs translated code, empties the cache, and lets
them all continue.

Set `DARLING_ARM64_SHARED_CODE=0` in a program's environment to give each
thread a cache of its own again (128 MiB each). Without direct guest memory
the caches are always private.

The `mldr_dynarmic` CTest runs its checks once with a shared and once with
private caches. It adds threads that create, run and destroy CPUs while
others run, a writer that rewrites and invalidates a function (through guest
instruction cache maintenance and through the host) while four CPUs call it,
and four CPUs translating more code than an 8 MiB cache holds.

`dynarmic-threads-guest.c` is a dynamic ARM64 program, built like
`dynarmic-hwcaps-guest.c`. It creates and joins 400 threads and prints the
time per thread, then rewrites a `MAP_JIT` function in every round (5000 by
default; an argument sets the count) while six threads call it, signal
handlers call it too, and ten forked children check, rewrite and call it in
a new thread. It prints `PASS` and exits 0, or exits with the number of the
first failed check. Compare the time per thread against a run with
`DARLING_ARM64_SHARED_CODE=0`.

## Persistent translations

With shared translations, a program's translations of code that comes from
files (its executable, dyld and the libraries dyld maps) are saved for its
next run, the way Rosetta keeps its translations in `/var/db/oah`. The files
are in the prefix under `/private/var/db/darling-jit/<uid>` (a directory
only that user can open), one per program, named after the identity of its
main executable. A process saves when it exits and, while it runs, 20 seconds
after it starts and every minute after that, when it has translated enough
new code since the last save. A file is written under a temporary name and
renamed, so processes of the same program never see one half written. The
least recently used files are removed when the directory grows past 1 GiB.

A process loads its program's file when it starts. A translation is used only
for code mapped from the same part of the same file (Mach-O UUID, CPU type,
file offset, inode, size and modification time) at the address it was made
for; with the cache, dyld goes to the same address in every process. Code that
is changed after it is mapped (made writable and written, or flushed from the
instruction cache) is translated again and is not saved, nor is generated
code such as `MAP_JIT` memory. A file written by another build of the backend,
for another configuration or CPU, a damaged or truncated file, and a file that
others than its user may write are not used.

Set `DARLING_ARM64_PERSISTENT_CACHE=0` in a program's environment to neither
load nor save translations.

The `mldr_dynarmic` CTest covers a first run that saves and a second that
translates nothing, a file that is loaded while its image is not mapped, a
changed or moved image, a range reserved before the image is mapped there,
code changed after it was mapped, a forked process, damaged, truncated and
group-writable files, and four processes saving at the same time.

`dynarmic-persistent-cache-guest.c` is a dynamic ARM64 program, built like
`dynarmic-hwcaps-guest.c`. It runs a computation spread over many small
functions, runs it again in a forked child, and rewrites a function in its own
`__TEXT` (made writable, written, flushed) which must then run as rewritten.
It prints `PASS` and exits 0 in its first run and in later runs, which use
the saved translations.

## Ahead-of-time translations

Darling's own arm64 libraries are translated when Darling is installed, the
way Rosetta translates the system libraries once instead of in every program.
The installation's last step runs `darling-aot` (in `libexec/darling/lib`),
which writes one file per library into the root under
`/private/var/db/darling-aot/<backend build>`; files of other backend builds
are removed. Without arguments it translates dyld and the libraries Cocoa,
Swift, WebKit and other common frameworks load, directly or not (`-a`: every
arm64 library with a system install name); it can be run by hand with
library paths relative to the root. Every run replaces all files: after one
with library paths only those libraries have translations, until it is run
without them again. Up to 8 processes (one per CPU; `-jN`: N, at most 16)
share the libraries, each with its own part of the area. Run by hand it needs
the rights to write there (an installation usually belongs to root): it tries
that before it translates anything, and ends with an error that names the
directory when it, or a library's file, cannot be written. Configure with
`-DDARLING_ARM64_AOT_INSTALL=OFF` to skip the step.

`darling-aot` runs nothing. It takes each library's entry points from the
function starts the linker recorded, its export trie, its defined symbols and
its stubs, and translates every block they lead to through direct branches
and calls. dyld gives each system library the same address in every process
(a slot from its install name) and dyld itself goes to the same address too,
so translations are made for the address the code will have. Each library's
translations lie at their own offset in an area reserved below the shared
translation cache, the same distance from the cache in every process, and
hold no absolute host address; a process maps a library's file there when
dyld maps that library, reads only the pages it runs, and shares them with
other processes until it links one. A block is registered the first time it
is looked up.

A file is used only for a mapping of the same library file (Mach-O UUID, CPU
type, size and modification time, to the second) from the same offset at the address it was
made for, by the same backend build, configuration and CPU, and only if root
or the user owns it and nobody else may write it. Code changed after it is
mapped is translated again. Set `DARLING_ARM64_AOT=0` in a program's
environment to translate everything as it runs. With the persistent cache on
as well, a program's file keeps what the libraries' files do not have.

### Shared caches

The libraries of an iOS Simulator runtime are in a dyld shared cache, a few
big files with all of the runtime's libraries. Its code is far too big to
translate as a whole, and hundreds of processes run the same small part of
it. So the programs say which part: with the persistent cache on, a process
that mapped a shared cache where it was built to be adds the addresses of the
blocks it had to translate to a record, one per cache file and user, at
`/private/var/db/darling-jit/<uid>/<cache UUID>-100000c.used` (64-bit
addresses, in the order they were first needed). Then

    darling-aot -v --shared-cache <root>/private/var/db/darling-jit/<uid> <cache file>...

translates the recorded blocks of the given cache files into
`<backend build>/<cache UUID>-100000c.aot` next to the records. From then on
every process of the user maps these translations when it maps the cache, as
with a library's file and with the same checks. The last quarter of the area
is kept for shared caches, the libraries have the rest. The command can be
run again when the records have grown; what does not fit is what was needed
last.

This happens by itself. When the records have not changed for two minutes, or
have kept changing for ten (as with a booted Simulator device), `darlingserver` starts `darling-aot --update <records>`, as the user, with the
lowest priority; not while the computer runs on its battery. It finds the cache
files through links that the programs leave next to the records
(`<cache UUID>-100000c.file`). It translates all files of a cache when one of
them has no translations of this backend build, or when the cache file was
written again. When only a record has grown, by more than a fifth since the
translations were made, it adds the new blocks to that file: the old
translations are taken over, and jumps from them to the new ones are linked.
For that each file has a part of the space, by the size of its record; when
one is full and would now get a quarter more, all are translated again. It does nothing with less than 2 GiB of free space on the disk. Before
that it removes what other backend builds made, so only one build's translations
stay. A running process of another build keeps the files it has mapped; when it
maps a cache later, it translates what it runs.

The server stops it after 15 minutes or at 1.5 GiB of memory, and it ends with
the server. A stopped update leaves no half file behind that a program would
use; until the next one the programs translate for themselves. The server also
does not start the job with less than 2.5 GiB of available memory.

    sudo defaults write /Library/Preferences/org.darlinghq.translation TranslateSharedCaches -bool false

turns all of this off: the job, also while it runs, and for programs started
afterwards the records and the use of translations that exist. The files stay,
and programs use them again when the setting is removed or set to true.

The space for translations of shared caches is 256 MiB of code, for each cache
of its own. One iPhone's worth of records takes up most of it. The blocks that
were needed last are left out when it is full, and each process translates
them for itself, as it does without the job. With several runtimes installed each
has its own files, and a process maps those of the cache it runs with.

Translations that a process makes are memory of its own; those in a file are
shared, and the kernel can drop them. When many programs start at once with a
cache that has no translations yet, each makes the same ones. So a process
that translated 4096 blocks of a cache or more looks every ten seconds, when it
makes a system call, whether the file is there or was replaced. If the file has
at least four fifths of those blocks, the process stops its threads for a
moment, empties its translation cache and loads the files again (20 to 100 ms).
A process that does not run does not look. One whose shared cache code was
changed or mapped over keeps what it has.

The `mldr_aot_update` CTest runs updates with a small made-up cache: when they
translate and when they do not, stopped updates, failed writes, little free space,
two at once, another cache, and files of other backend builds.

The `mldr_dynarmic` CTest translates code ahead of time and runs it in later
processes without translating, with two libraries side by side; it checks
that another file, a changed file, another offset, an unmapped library, a
damaged, truncated or world-writable file and a library made for a place
another one holds are not used, that a copy of the file (another inode) is,
and that code rewritten after it was mapped runs as rewritten.
