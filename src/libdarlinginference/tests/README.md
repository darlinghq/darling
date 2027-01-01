Copyright (C) 2026 Lubos Dolezel

# Inference fixtures

`portrait.rgb` stores the 256 × 256 packed RGB preview of NASA photograph AS11-37-5528,
Neil Armstrong in the lunar module. The original is in the U.S. public
domain. The preview uses EXIF orientation and a bilinear resize. The
landscape inference test selects rows at the centers of its smaller grid.
The Vision guest test embeds the same file in its executable. On macOS, the
test also accepts the fixture path as its only argument.
[Photograph and rights record](https://commons.wikimedia.org/wiki/File:Neil_Armstrong.jpg)

The reference masks were produced with the respective MediaPipe float16/1
TFLite model using LiteRT 2.5.0 with one worker. The inputs are the RGB
portrait, a two-dimensional color ramp, and xorshift32 noise with seed 2026.
The output stores rows of unsigned little-endian 16-bit integers scaled by
65535. This quantization introduces at most 0.000008 error.

To run the host tests from the source root:

```sh
cmake -S src/libdarlinginference/tests -B build-inference -DCMAKE_BUILD_TYPE=Release
cmake --build build-inference -j4
ctest --test-dir build-inference --output-on-failure
```
