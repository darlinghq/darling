# native_libs: libpng, libjpeg, libtiff, giflib, FreeType and HarfBuzz for a guest on a macOS host

SPDX-License-Identifier: GPL-3.0-only

Onyx2D, CoreGraphics and CoreText draw pictures and text with libraries of the host. On Linux those are ELF libraries behind `wrap_elf()`
(`/usr/lib/native/lib<name>.dylib`). A macOS host has none of them, so `build.sh` builds them as Mach-O code under the same install names.
`host_prefix/` has stand-ins with the same names that abort; they are for configure and link only, these here are for running.

```sh
export LIBSYSTEM=DIR LIBZ=ROOT/usr/lib/libz.1.dylib LIBC_INCLUDE=DIR:DIR CXX_INCLUDE=DIR:DIR   # inputs, see the head of build.sh
native_libs/build.sh arm64 OUT        # or x86_64; OUT/arm64/lib and OUT/arm64/include
native_libs/check.py arm64 OUT/arm64/lib --libsystem "$LIBSYSTEM" --libz "$LIBZ"
```

`LIBSYSTEM` holds a `libSystem.tbd`. For a Darling root, `fwbuild/root_tbd.py ROOT ARCH DIR` writes it from the names that the root's libSystem
and the libraries it re-exports offer. Nothing is installed, and nothing that was built is run, so an x86_64 set can be built on any Mac.

## Sources

`pins.tsv` has the URL and the SHA-256 of each archive; `host_prefix/fetch.sh` downloads and checks them. Nothing of them is in this repository.
The hashes were recorded after an https download. No publisher's checksum or signature was compared, so they prove that later downloads are the
same bytes, nothing more.

| Package | Version | Licence | Built |
|---|---|---|---|
| libpng | 1.6.59 | libpng-2.0 | default configuration; NEON on arm64, plain C on x86_64 |
| libjpeg-turbo | 3.2.2 | BSD-3-Clause, IJG, Zlib | its CMake files, libjpeg 8 interface, no SIMD |
| libtiff | 4.7.2 | libtiff (BSD-like) | default configuration with zlib and JPEG only, no mmap |
| giflib | 6.1.3 | MIT | the library, no tools |
| FreeType | 2.15.0 | FTL or GPL-2.0 (we use FTL) | every module but hvf, which needs a library of Apple |
| HarfBuzz | 15.2.0 | Old MIT | darlinghq/darling-harfbuzz `bb9801b92b56`, with Darling's own options; an object, hidden in CoreText |

Binaries of these packages must carry their notices.

## The four frameworks on top

`tests/mldr/macos/fwbuild/real/{colorsync,onyx2d,coregraphics,coretext}.cfg` build ColorSync (from `src/frameworks`), Onyx2D, CoreGraphics and CoreText
(from cocotron) with `fwbuild.py`, for both architectures:

```sh
N=OUT/arm64; R=tests/mldr/macos/fwbuild/real
fwbuild.py --arch arm64 --libsystem "$LIBSYSTEM" --darling-cmake cmake --libc-include DIR... --out FW \
  --var SDK=DARLING --var NATIVE=$N/include --var FONTCONFIG=DIR --var ROOT=ROOT \
  --dep FreeType=$N/lib/libFreeType.dylib --dep png=$N/lib/libpng.dylib --dep jpeg=$N/lib/libjpeg.dylib --dep tiff=$N/lib/libtiff.dylib \
  --dep gif=$N/lib/libgif.dylib --dep harfbuzz=$N/lib/harfbuzz.o --dep fontconfig=PATH --dep elfcalls=PATH --dep z="$LIBZ" \
  --dep objc=... --dep dispatch=... --dep icucore=... --dep cxxabi=... --dep CoreFoundation=... --dep Foundation=... \
  --dep IOKit=... --dep IOSurface=... --dep OpenGL=... \
  ColorSync::$R/colorsync.cfg Onyx2D::$R/onyx2d.cfg CoreGraphics::$R/coregraphics.cfg CoreText::$R/coretext.cfg
```

- `SDK` is a Darling checkout with its submodules; its framework headers go into `--libc-include`. Use headers of the same revision as the
  sources: CoreText needs the Onyx2D headers that fit it.
- `ROOT` is the guest root that the dependencies come from, `FONTCONFIG` a directory with `fontconfig/fontconfig.h`.
- `fontconfig` and `elfcalls` are inputs: no library for them is built here. `host_prefix/` has a fontconfig stand-in without fonts.
- Give `check.py` the results with `--framework CFG BINARY`.

Onyx2D needs changes from darlinghq/darling-cocotron: draft #3184 (Mach-O libjpeg and libtiff; without it a JPEG or TIFF picture goes
through the calling convention and the allocator of an ELF library), draft #3185 (the system font stands in for a missing one; with a fontconfig
that finds nothing there is no text without it), and the merged GIF/BMP fixes (#3177, #3178, #3179, #3180). It builds without #3184/#3185,
but does not draw correctly.

Prerequisites: `clang`, `clang++`, `cmake` (for libjpeg-turbo), `codesign`, `lipo`, `nm`, `otool`, `python3`, and `curl` (for `fetch.sh`).
`colorsync.cfg` builds the ColorSync framework only and skips generating `.icc` profiles.

Not built here: the window backends of CoreGraphics, and ppc and i386 libraries.

Tests: `tests/mldr/macos/native_libs_test.sh`.
