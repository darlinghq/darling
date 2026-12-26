# macOS GUI bridge (dmfb v1)

A guest process draws into a shared-memory framebuffer (`dmfb.h`); the host bridge (`bridge.m`) validates each
frame, keeps its own copy and presents it, or saves it offscreen with `--render-to` and `--dump-bgra`. The bridge
spawns the guest after `--`. Nothing here opens a window unless `--show` is given; the tests never do.

## Suites

- `run.sh`: G0. Protocol layout, offscreen render, hostile writers (also under ASan), mutation probes.
- `g1.sh [arm64|x86_64|all]`: G1a, below.
- `g2.sh [arm64|x86_64|all]`: G2, input events, at the end.
- `g2b.sh [arm64|x86_64|all]`: G2b, frame resize and backing scale, below.

## G1a: the guest draws, the host compares exact pixels

G1 in the GUI ladder asks a guest to draw shapes and text. Literal CoreGraphics needs the objc runtime and CF, which
do not exist yet (G1b). G1a proves the rest with our own library:

- `dmdraw.h`: freestanding integer 2D library (clear, premultiplied source-over rectangles and outlines, Bresenham
  lines, midpoint filled circles, a hand-typed 5x7 font). No libc, no float, no antialiasing. `dmdraw_test.c` and
  `dmdraw_probes.py` test it on the host.
- `dmfb_guest.h`: the guest side of the protocol over raw syscalls (arm64) or the private libSystem (x86_64 under FEX).
- `g1_guest.c`: draws one 256x192 scene in three frames: everything, two declared text boxes, and an undeclared
  change that must not show.
- `check_g1.py`: the golden, a separate Python rasteriser written from the spec in its docstring.

`g1.sh` runs the guest as arm64 and as x86_64 under FEX, requires both the raw dump and the PNG to equal the golden,
requires the two raw dumps to be byte-identical, rejects hostile frames sent after real content, and runs mutation
probes (each must fail the check). Needs an arm64 macOS host with Xcode command line tools, cmake and ninja (for the
FEX harness; the first x86_64 run builds it under `build-macos/fex`).

Limits: integer shapes only; anything outside the frame is clipped (huge sizes are clamped, far-away lines and
circles draw nothing, never UB or a hang). The font covers 0-9, A-Z (a-z fold to A-Z), `.`, `-`, `:`; a space is
blank and any other byte draws a solid 5x7 block. Text is clipped at the right edge.
See `known-issues.md` and `PROVENANCE.md`.

## G2: input events reach the guest

The ring in `dmfb.h` carries 32-byte `dmfb_event` records from the bridge to the guest: mouse move, down, up and
drag, scroll, key down and up, text, focus and close. Counters are free-running 32-bit values (slot = counter % 64);
the bridge writes the head and the guest the tail, each with release stores. A full ring drops the newest event and
counts it in `ring_dropped`. The bridge keeps its own head and counts and validates the guest's tail before every
push (`REJECT: ring tail invalid`, exit 3); the guest exits 7 on an impossible head.

- `dmfb_host_input.h`: public `NSEvent` to `dmfb_event` translation (top-left origin, scaling, clamping, modifiers,
  repeat flag). `input_test.m` tests it on synthetic events with no window.
- `bridge.m --events FILE`: replays a script in lockstep, one event per accepted guest frame; `FrameView` overrides
  feed the same push under `--show` (not exercised by the suite).
- `dmg_next_event()` in `dmfb_guest.h`: non-blocking consumer for arm64 and x86_64 guests.
- `g2_guest.c` and `check_g2.py`: a reactive guest and its independent golden. `ring_test.c` covers the ring.

`g2.sh` runs the host tests (also ring_test under ThreadSanitizer), the scripted scene, a hostile tail, a ring overflow
(64 delivered, 36 dropped) and mutation probes, as arm64 and as x86_64 under FEX with byte-identical frames.
Scroll units follow `hasPreciseScrollingDeltas` (pixels for trackpads, lines for wheels). Scripted pointer
coordinates are clamped to the frame. Not covered: real window input, key repeat timing and focus changes. See `known-issues.md`.

## G2b: frame resize and backing scale

Additive fields in `dmfb.h` keep v1 G0/G1a/G2 compatibility (`0` scale defaults to `100` = 1x): bridge-written
`req_width`, `req_height`, `req_scale` (bytes 48..59), `DMFB_EV_RESIZE = 11`, and guest-written `frame_scale`
(byte 108, allowed range 50..400, i.e. 0.5x..4.0x). `dmhost_resize()` translates backing size and
`backingScaleFactor` for live windows, and `bridge.m` accepts `--max-size WxH`, `--scale N`, `--snap-dir DIR`,
and scripted `resize W H [SCALE]` / `snap TAG` directives.

- `g2b_guest.c` and `check_g2b.py`: a reactive resize/scale guest and its independent golden rasteriser.
- `g2b.sh`: runs `layout_test`, `input_test`, CLI/script validation negatives, a multi-size/scale scene
  (`256x192@150` -> `320x240@200` -> `240x180@150` -> `240x180@200` -> `160x120@100`), hostile `oversize` and `badscale` guests
  (rc 3 with previous frame preserved), byte-identical arm64 and FEX x86_64 `.raw` snapshots, and mutation probes.
  Not covered: live `--show` `NSWindow` drag-resize / `windowDidChangeBackingProperties:` delivery. See `known-issues.md`.
