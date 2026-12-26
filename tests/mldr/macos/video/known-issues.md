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

- `v0.sh` repeats the launch and dyld build lines of `libsystem_helpers.sh` because that script runs its tests when
  sourced. A later `launch_build` function in `mach_common.sh` would let both share them.
- `co64` (64-bit chunk offsets) is not exercised: ffmpeg writes `stco` for these small clips.
- The guest run on Intel (x86_64) hosts waits for the dynarmic host adapter. There `V0_HOST_SMOKE=1` runs only the
  host side (clips, `vidref table`, `vidref timeline`, `vidref assert-*`).
- With no `elst`, movdump dies when the media duration is not an exact number of movie ticks.
