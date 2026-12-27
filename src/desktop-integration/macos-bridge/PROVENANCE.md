# Provenance: GUI bridge (`src/desktop-integration/macos-bridge/`)

Rules: Darling's `AGENTS.md` sections 4, 5 and 7 apply (clean-room). The platform-wide licence set is in
`src/startup/mldr/macos/PROVENANCE.md`; this file covers only the files in this directory.

## Licence and sources

- Every file here is original Darling code, GPL-3.0-only (SPDX line at the top of each file).
- No third-party source, font, image or resource is vendored. The glyph table in `dmdraw.h` (G1a) is typed by
  hand from a 5x7 dot grid; no font file, public domain or otherwise, was read or copied.
- The drawing algorithms are the public textbook ones: Bresenham's line algorithm and the midpoint circle
  algorithm, with premultiplied source-over compositing as `src + dst * (255 - a) / 255`.
- The golden images are computed by `check.py` and `check_g1.py` from the written spec, with an
  implementation independent of the C guests. They are never captured from a platform renderer.

## Apple material

- No Apple binary, header, disassembly, class-dump or resource is read, copied or used as an oracle.
- The bridge calls only public macOS APIs (AppKit, QuartzCore, ImageIO, CoreGraphics) on the host, to
  present or save the guest's framebuffer. The host CGBitmapContext may later serve as a black-box
  differential for antialiased shapes (G1b); it is never the golden, because its output depends on the
  OS version.
- G1b candidates, not used yet: the submodules `src/external/cocotron` and `src/external/OpenCoreGraphics`.
  Their licence files were not read (neither is checked out in the tree this was written in). Read and
  record them here before any code is reused.

## Known limits

- Tearing: the guest publishes one frame at a time and waits for the bridge's ack, so the bridge never
  copies while an honest guest writes. A hostile guest can still change pixels during the copy; the bridge
  stays memory-safe (see `known-issues.md`) but may show a mixed frame.
