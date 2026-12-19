# macOS GUI bridge (dmfb v1)

A guest process draws into a shared-memory framebuffer (`dmfb.h`); the host bridge (`bridge.m`) validates each
frame, keeps its own copy and presents it, or saves it offscreen with `--render-to` and `--dump-bgra`. The bridge
spawns the guest after `--`. Nothing here opens a window unless `--show` is given; the tests never do.

## Suites

- `run.sh`: G0. Protocol layout, offscreen render, hostile writers (also under ASan), mutation probes.
- `g1.sh [arm64|x86_64|all]`: G1a, below.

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
