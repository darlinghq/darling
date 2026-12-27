# gmem: guest memory with 4K pages over 16K host pages

API and error values: `gmem.h`. Tests: `tests/gmem_run.sh`; mutation probes: `python3 -I tests/gmem_probes.py`.
Probed on macOS 26.1 arm64: host `mprotect` and `mmap(MAP_FIXED)` at 4K offsets return EINVAL.

## Model

One window `[base, base+size)` is reserved PROT_NONE; guest address == host address. A per-4K table
holds prot, mapped and shared bits. Each 16K host page is set to the union of its mapped 4K pages
(the host also implies R for W or X). Callers must not run guest threads that execute from a
host page while a neighbour is changed (the zero fill briefly makes it RW).

## Rules

- Unmapped 4K pages in a backed host page always read as zero (freed pages are zero-filled; a host
  page with no mapped page is dropped back to the reservation).
- A host page never becomes W+X through a union: the later request fails with `GMEM_EWXUNION` and
  nothing changes. A single page asking W|X goes to the host, which refuses it (EACCES).
  Consequence: a guest that mixes RW data and RX code in one 16K page (x86_64 segments with 4K alignment may
  do) fails at the second request. The loader must pad such segments to 16K, or the engine must be
  allowed to keep X off the host and rely on `gmem_check` (not done here).
- PROT_NONE or read-only on a 4K page whose host page stays accessible: under default union mode (`g_strict == 0`), the host allows the access and `gmem_check` denies it. Under opt-in strict mode (`gmem_set_strict(1)`), mixed 16K host pages use the intersection of their 4K pages (`hinter`, unmapped slots count as `0`), so permitted accesses on neighbouring 4K pages fault into `fex_host` and are checked/emulated at 4K granularity (`gmem_host_prot`, `gmem_host_sync`, `fex_mem_emu.h`) while forbidden accesses exit 70. The same strict check covers write-to-read-only 4K pages next to writable ones.
- Private file mappings are copies (pread into anonymous memory, any 4K offset, EOF reads zero),
  so they see no later file changes and cost a read. `MAP_SHARED` needs addr, len and offset
  multiples of 16K, a file, and unmaps whole host pages only (`GMEM_EINVAL` otherwise).
- Private file copies read in chunks of at most 1 GiB (the host refuses larger counts), so maps over
  2 GiB work. A copy that fails after reading is cleared and its host pages are dropped again.
- A shared map must start its last host page inside the file (`GMEM_EINVAL` otherwise), so every
  mapped page can be read. A file truncated after mapping can still raise SIGBUS: an engine concern.
- Icache: `gmem_map` of a private file copy with X, and `gmem_protect` to a prot with X, invalidate
  the range (a resident neighbour keeps the host page, so a copy can otherwise run stale: 2499 of
  5000 runs without it). `gmem_unmap` zero-fills a resident host page without invalidating, so the
  engine's `gmem_check` must stop execution of freed pages. Shared file mappings are the kernel's.
- Errors: host errnos from mmap, mprotect, fstat and pread pass through unchanged, so -9, -12, -13,
  -22 and others can come from the host or from gmem; only `GMEM_EWXUNION` (-1000) is unique.
  Rollbacks after a host failure are best effort; one that fails is reported as `GMEM_EIO`.
- `gmem_fini` exists for the tests; the launcher never unmaps its window.
- Exec: pages are mapped without PROT_EXEC and mprotect'ed after (see `macho_map.c`, QUIRK).
- A failed map or protect leaves table and host as before; a host failure inside unmap is not rolled back. A call that
  changed something it did not put back returns `GMEM_EIO`, never the host's own code (see `gmem.h`).
- A host page whose release failed is marked, and the next map over it replaces its memory before using it.

## Threads: lock, pins, unmap under a pin

One spinlock, async-signal-safe, covers every read and change of the table and the counts, so any thread and the fault
handler may call in. A thread that faults inside gmem and re-enters exits 70 instead of spinning. Nothing holds it across a
blocking host call; `gmem_map` does hold it while copying a private file.

- Each host page counts its raises. The first sets the union, the last lower the intersection; host protection is the union
  while the count is above zero. `gmem_pin` is `gmem_check` plus a raise in one step (a failed pin counts nothing). The syscall
  copies of `fex_host` and `guest_sys_path` take one; `ppcg_host`, `ppc_mach.c` and `GuardedCodeViews` do not. `gmem_unpin` without a pin exits 70. Union mode counts too, for the next rule.
- Unmapping a pinned page completes for the guest at once and never waits; the pin only keeps the host address usable. A
  host page with no 4K page left is replaced by anonymous scratch memory in one `MAP_FIXED`, which also puts a shared file
  out of reach; one with neighbours is zero-filled and kept RW without X. Either is marked pending, and the last lower zeroes
  the holes again and then drops the page or restores its protection. A map into a pending page zeroes it first; a shared map
  replaces it and ends the pending state. So a caller may free the address range right after the unmap: a late host write
  into a reused address lands in the new mapping, as on macOS.

## FEX hook points (`FEXCore/HLE/SyscallHandler.h`)

Wired in `src/startup/mldr/emu/fex/macos/fex_host.cpp` for Mach-O `x86_64` and `i386` guests:
- After initial load, `load_macho` enables strict 4K intersection (`gmem_set_strict(1)`).
- Every host syscall access to guest memory holds a pin (`GuestMemAccess`, `guest_sys_path`); a failed pin is EFAULT.
- JIT accesses that fault go to `on_signal()`, which decides by the fault status, not by whether the page is mixed now.
  An alignment fault (an atomic or ordered access across 16 bytes) runs FEX's unaligned handler under a pin, sharing its
  split-lock mutex. Any other fault on a permitted page is emulated while the page is mixed (`emu_mixed_access`,
  `fex_mem_emu.h`, with the host's own atomic instructions) and retried once it is not; the same fault again with no
  change to its host page exits 70 (a truncated shared file). Denied accesses exit 70.

- `NeedsCodeValidation`: false for guest X pages, which never share a host page with W. True for
  X pages mapped from a shared file (the file can change under us).
- `CanReadGuestCode(start, len)`: true when `[start, start+len)` is inside the window, readable by `gmem_check`, and every covered 16K host page's intersection allows read.
- `GuardedCodeViews(GuestHostPage, Views)`: for a mixed 16K host page whose intersection lacks read, copies readable 4K pieces under transient `gmem_host_sync(..., 1)` into a 16K scratch buffer and restores the host page before decoding.
- Syscall path (read, write, mmap arguments): `gmem_pin` around the access (`gmem_check` first where the call must fail early).
- Engine loads and stores: the interpreter engines (PPC, 68k) call `gmem_check` per access;
  each call takes the lock and reads one table byte per touched 4K page, so a per-access call is the hot-path concern.
