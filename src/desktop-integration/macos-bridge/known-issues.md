# GUI bridge known issues

- A guest that publishes a huge `seq_ready` locks out all later frames (sequence must not go backwards);
  the bridge keeps the last good frame and reports rejections (first 8, then every 100th). Decide later
  whether it should drop the guest instead.
- Frames can tear when the guest writes pixels during the bridge's copy (see PROVENANCE.md).
- A SIGBUS in the middle of a frame copy can leave the bridge's private buffer half updated; a later
  `--dump-bgra` or render shows that mix. A SIGBUS outside the mapping is not recovered, and no test
  triggers one safely, so that branch is covered by review only.
- G1a draws only integer, non-antialiased shapes and a 5x7 ASCII bitmap font; antialiasing, gradients
  and real fonts wait for G1b (literal CoreGraphics). Drawing is clipped to the frame only (no clip regions);
  unsupported text bytes draw a solid 5x7 block.
- FEX (x86_64 guests): an unaligned 8-byte store into a MAP_SHARED mapping, for example `*(uint64_t *)(m + 0x4c) = 1`,
  raises a guest SIGBUS ("guest memory fault"), with or without a prior munmap. clang merges neighbouring 4-byte
  header stores into such a store, so `set_frame` uses volatile 4-byte stores. Fix belongs in the FEX harness or
  JIT; no failing guest is committed.
- G2 input: a full ring drops the newest event and counts it in `ring_dropped` (offset 520); the guest is not
  told which event was lost. The key repeat flag only comes from AppKit, scripted events never set it.
- G2 input: no IME, clipboard, drag and drop or cursor shape; resize and backing scale are covered offscreen by G2b
  (not G3: G3 in FEASIBILITY is CFRunLoop + NSApplication), while live `--show` `NSWindow` resize and backing-property
  notifications remain unexercised by headless suites.
