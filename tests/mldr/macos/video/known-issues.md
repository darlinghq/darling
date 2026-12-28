# V0 video: known issues

## AVAssetReader changes raw 2vuy bytes above a size threshold (macOS 26.1, observed 2026-12-26)

`AVAssetReaderTrackOutput` with `outputSettings:nil` on an uncompressed `2vuy` `.mov` returns a `CVPixelBuffer`
whose bytes (rows of `width*2`, padding removed) differ slightly from the stored sample bytes at larger
frame sizes. The probe used a per-frame changing `geq` pattern and compared every row of the first 3 frames.

- Exact: 64x48, 128x96, 400x16, 16x400.
- Differs: 256x192 (192 to 1152 bytes of 98304 per frame), 320x240, 400x400 (2000 to 2400 of 320000; 14.7k
  with a `testsrc2` pattern), 480x480, 512x512, 640x480. The differences are small (+1 or more per byte).
- 100x100: the comparison program printed no frames at all; not investigated.
- The threshold lies between 12288 and 49152 pixels; it was not narrowed further.

The original plan used 400x400 for clip (a). Diff B (and the "no repacking" check in `vidref timeline`) needs
the reader output to equal the stored bytes, so V0 uses 64x48 for every clip. Clip (a) gets its several `stsc`
runs from 400 frames instead (ffmpeg's ~1 MiB chunk cap gives runs of 170 and 60 samples).

Consequence for later rungs: any rung that compares guest bytes with `AVAssetReader` passthrough output of
raw 2vuy must stay at small sizes, or compare against the `AVSampleCursor` storage bytes instead.

## Open items

- `v0.sh` repeats the launch build lines of `libsystem_helpers.sh` because that script runs its tests when
  sourced. A later `launch_build` function in `mach_common.sh` would let both share them.
- `co64` is exercised only by clip o (clip n with every offset moved 4 GiB out of the file, expected "sample outside the file"). A
  clip with valid offsets above 4 GiB would need a media file over 4 GiB.
- A truncated `st_size` in the guest's `fstat` is not caught: no clip is over 4 GiB.
- The guest run on Intel (x86_64) hosts waits for the dynarmic host adapter. There `V0_HOST_SMOKE=1` runs only the
  host side (clips, `vidref table`, `vidref timeline`, `vidref assert-*`).
- With no `elst`, movdump dies when the media duration is not an exact number of movie ticks.
- V1 (`V0_GUEST=x86_64` or `i386`) runs on arm64 hosts only (FEX), with a FEX build in `FEX_OUT`; it never builds one. i386
  also needs the cctools-port ld64 in `LD64`. i386 needs `__udivdi3` and `__umoddi3`, which the macOS SDK's compiler-rt
  exports (with `__divdi3` and `__moddi3`) and our libSystem exports none of, so `v0.sh` links compiler-rt.
- `movdump` ends with `exit(0)` because of a `fex_host` defect: an x86_64 guest has `LC_MAIN`, and real dyld calls libSystem's
  `exit` after `main` returns, but `fex_host`'s return glue (`fex_host.cpp`, near line 1783) makes the raw exit syscall, so
  buffered stdout is lost.
