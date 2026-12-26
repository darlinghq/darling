# Known issues: FEX x86 harness (`emu/fex/macos/fex_host.cpp`)

- The 4K-over-16K software layer (`gmem`) is not wired into the FEX harness yet, so a guest `mprotect` of a single 4K page
  inside a 16K host page is a no-op: the host cannot protect at 4K, and only 16K-aligned `PROT_NONE` ranges fault. Seen with a
  review guest that protects one 4K page and then stores, loads or runs a locked add on it (the access succeeds instead of
  exiting 70). The misaligned-access fix does not change this.
- Misaligned locked operations that split a cache line use FEX's dual CAS (`StrictInProcessSplitLocks` is not set), which is not
  atomic across threads. See PROVENANCE.md. The harness runs a single guest thread, so nothing observes it.
