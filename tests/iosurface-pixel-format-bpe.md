# IOSurface pixel-format bytes-per-element and Metal texture backing regression

Compile `iosurface-pixel-format-bpe.m` as a Darwin Objective-C executable linked
against `Foundation`, `IOSurface`, `CoreFoundation`, and `Metal`, then run inside
Darling with Metal enabled:

```
DARLING_ENABLE_METAL=1 darling shell /path/to/iosurface-pixel-format-bpe
```

When `DARLING_ENABLE_METAL=1` is set, the test requires a working `MTLDevice`
and verifies `newTextureWithDescriptor:iosurface:plane:` across linear pixel
formats as well as `IOSurface` geometry, bi-planar defaults, boundary inputs,
and Mach port serialization.

On baseline `darling`, omitting `kIOSurfaceBytesPerElement` defaults every
surface to `4` bytes per element (so `'L008'`, `'2C08'`, `'L016'`, `'RGhA'`,
`'420v'`, and `'x420'` report wrong element sizes), and on baseline
`darling-metal`, `newTextureWithDescriptor:iosurface:plane:` returns `nil` for
formats outside the 7-entry whitelist (`'l10r'`/`BGR10A2Unorm`,
`'L016'`/`R16Unorm`, `'2C16'`/`RG16Unorm`, `'L00h'`/`R16Float`, `'2C0h'`/`RG16Float`,
`'L00f'`/`R32Float`, `'2C0f'`/`RG32Float`, `'RGfA'`/`RGBA32Float`).

Specification: `CoreVideo/CVPixelBuffer.h` pixel format constants and Indium's
`pixelFormatToByteCount` / `pixelFormatToVkFormat` linear uncompressed color
formats.
