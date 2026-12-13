# GUI bridge known issues

- A guest that publishes a huge `seq_ready` locks out all later frames (sequence must not go backwards);
  the bridge keeps the last good frame and reports rejections (first 8, then every 100th). Decide later
  whether it should drop the guest instead.
- Frames can tear when the guest writes pixels during the bridge's copy (see PROVENANCE.md).
- A SIGBUS in the middle of a frame copy can leave the bridge's private buffer half updated; a later
  `--dump-bgra` or render shows that mix. A SIGBUS outside the mapping is not recovered, and no test
  triggers one safely, so that branch is covered by review only.
- G1a draws only integer, non-antialiased shapes and a 5x7 ASCII bitmap font; antialiasing, gradients
  and real fonts wait for G1b (literal CoreGraphics). Pixels outside the frame are skipped, not clipped to a region.
