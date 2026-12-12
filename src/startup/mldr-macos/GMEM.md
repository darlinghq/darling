# gmem: guest memory with 4K pages over 16K host pages

API and error values: `gmem.h`. Tests: `tests/gmem_run.sh`; mutation probes: `python3 -I tests/gmem_probes.py`.
Probed on macOS 26.1 arm64: host `mprotect` and `mmap(MAP_FIXED)` at 4K offsets return EINVAL.

## Model

One window `[base, base+size)` is reserved PROT_NONE; guest address == host address. A per-4K table
holds prot, mapped and shared bits. Each 16K host page is set to the union of its mapped 4K pages
(the host also implies R for W or X). Callers serialize calls and must not run guest threads that
execute from a host page while a neighbour is changed (the zero fill briefly makes it RW).

## Rules

- Unmapped 4K pages in a backed host page always read as zero (freed pages are zero-filled; a host
  page with no mapped page is dropped back to the reservation).
- A host page never becomes W+X through a union: the later request fails with `GMEM_EWXUNION` and
  nothing changes. A single page asking W|X goes to the host, which refuses it (EACCES).
  Consequence: a guest that mixes RW data and RX code in one 16K page (x86_64 segments with 4K alignment may
  do) fails at the second request. The loader must pad such segments to 16K, or the engine must be
  allowed to keep X off the host and rely on `gmem_check` (not done here).
- PROT_NONE on a 4K page whose host page stays accessible: the host allows the access, `gmem_check`
  denies it. The same holds for a write to a read-only 4K page next to a writable one.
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
  Rollbacks after a host failure are best effort and their errors are ignored.
- `gmem_fini` exists for the tests; the launcher never unmaps its window.
- Exec: pages are mapped without PROT_EXEC and mprotect'ed after (see `macho_map.c`, QUIRK).
- A failed map or protect leaves table and host as before; a host failure inside unmap is not rolled back.

## FEX hook points (`FEXCore/HLE/SyscallHandler.h`)

Wired in `src/startup/mldr-macos/emu/fex/fex_host.cpp` for Mach-O guests: the mapper maps segments through gmem without PROT_EXEC, and the syscall
path (stack arguments, write buffers) uses `gmem_check`. Not wired: the JIT's own loads and stores, so a 4K page that is unmapped or
read-only inside a populated host page stays accessible to guest code; and the items below.

- `NeedsCodeValidation`: false for guest X pages, which never share a host page with W. True for
  X pages mapped from a shared file (the file can change under us).
- `CanReadGuestCode(start, len)`: `gmem_check(start, len, GMEM_PROT_READ) == 0`.
- `GuardedCodeViews`: a host page whose union is 0 but has mapped pages is guarded; the frontend
  would copy the bytes out through a temporary RW window (not implemented in gmem).
- Syscall path (read, write, mmap arguments): `gmem_check` before touching guest memory.
- Engine loads and stores: the interpreter engines (PPC, 68k) call `gmem_check` per access;
  cost is one table byte per touched 4K page, so a per-access call is the hot-path concern.
