# Known issues: FEX x86 harness (`emu/fex/macos/fex_host.cpp`)

- The 4K-over-16K software layer (`gmem`) is not wired into the FEX harness yet, so a guest `mprotect` of a single 4K page
  inside a 16K host page is a no-op: the host cannot protect at 4K, and only 16K-aligned `PROT_NONE` ranges fault. Seen with a
  review guest that protects one 4K page and then stores, loads or runs a locked add on it (the access succeeds instead of
  exiting 70). The misaligned-access fix does not change this.
- Misaligned locked operations that split a cache line use FEX's dual CAS (`StrictInProcessSplitLocks` is not set), which is not
  atomic across threads. See PROVENANCE.md. The harness runs a single guest thread, so nothing observes it.

# Known issues: dmac front end (`dmac/`)

- A guest can exit 64 to 69 like dmac does; only the `dmac:` stderr prefix tells them apart.
- dmac and the engine each parse the fat header. A file dmac accepts and an engine rejects fails loud with the
  engine's own status (66 or 70 from the engine, not from dmac).
- `fex/macos/mkguest.py` builds an x86_64 Mach-O for hello only, so `run.sh` checks engine status passthrough with
  the i386 exit 3 guest and the arm64 exit 7 and 3 guests.
- Not run: libSystem-linked i386 and ppc guests (need the B1 ld64 toolchain), `--libsystem` through a real engine
  (the argv is tested with stub engines only), 68k (refused by design) and hardened or quarantined downloaded binaries.
- The guest alarm default of 10 s (status 70) belongs to `fex_host` and `ppcg_host`; dmac forwards `--alarm` only.
