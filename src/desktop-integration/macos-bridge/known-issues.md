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
- Fixed in 04fcf9053b and a8fda8b023: an unaligned 8-byte store into a MAP_SHARED mapping from an x86_64 guest under
  FEX (`*(uint64_t *)(m + 0x4c) = 1`) used to raise a guest SIGBUS. The harness now emulates misaligned JIT accesses;
  `tests/mldr/macos/x86guest/unalign.c` covers it. `set_frame` keeps its volatile 4-byte stores.
