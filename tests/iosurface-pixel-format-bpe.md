# IOSurface element size when kIOSurfaceBytesPerElement is left out

`iosurface-pixel-format-bpe.m` pins what `IOSurfaceCreate` does when the
properties omit `kIOSurfaceBytesPerElement`, as observed on macOS 26.7.3 and
10.14.4: the surface has 1 byte per element for every pixel format, and a
biplanar format without `kIOSurfacePlaneInfo` still has no planes. An explicit
element size is kept, 0 is refused, and explicit plane information makes the
planes it names. The test passes unchanged on both Macs.

Compile it as an Objective-C executable linked against `Foundation`,
`IOSurface` and `CoreVideo` (x86_64 and i386), then run it inside Darling:

```
darling shell /path/to/iosurface-pixel-format-bpe
```

Code that needs another element size (4 for BGRA, say) has to pass
`kIOSurfaceBytesPerElement`, as it has to on macOS.
