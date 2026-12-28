# Provenance: stand-in libraries for cocotron on a macOS host (`src/startup/mldr/macos/host_prefix/`)

Nothing from the packages below is in this repository. `build.sh OUT` downloads the pinned release archives into `OUT/dl`,
checks each SHA-256 (`pins.tsv`), extracts each into its own new directory under `OUT/src`, and copies only public headers into the
prefix `OUT/prefix`. No script, build file or source of an archive is run or compiled. The shared libraries of the prefix are our own
text (`gen_stubs.py` writes them from `decisions.tsv` and the headers; GPL-3.0-only): one function per name that cocotron calls,
returning a failure value or aborting with `host_prefix stub: NAME`.

| Package | Version | Archive (URL in `pins.tsv`) | SHA-256 | Licence of the headers we copy | Taken |
|---|---|---|---|---|---|
| libpng | 1.6.47 | `libpng-1.6.47.tar.xz` (download.sourceforge.net/libpng) | `b213cb38...3631` | libpng-2.0 | `png.h`, `pngconf.h`, `scripts/pnglibconf.h.prebuilt` as `pnglibconf.h` |
| FreeType | 2.13.3 | `freetype-2.13.3.tar.xz` (download.savannah.gnu.org) | `05503506...3289` | FTL or GPL-2.0 (we use FTL) | `ft2build.h`, `include/freetype/` (`ftoption.h`, `ftmodule.h` as shipped) |
| fontconfig | 2.16.0 | `fontconfig-2.16.0.tar.xz` (freedesktop.org) | `6a33dc55...6ed220` | HPND-sell-variant | `fontconfig/{fontconfig,fcfreetype,fcprivate}.h` |
| libjpeg-turbo | 3.0.4 | `libjpeg-turbo-3.0.4.tar.gz` (GitHub release) | `99130559...b76b` | BSD-3-Clause, IJG, Zlib | `jpeglib.h`, `jmorecfg.h`, `jerror.h`, `turbojpeg.h`; `jconfig.h` from `jconfig.h.in` |
| libtiff | 4.7.0 | `tiff-4.7.0.tar.xz` (download.osgeo.org) | `273a0a73...1017` | libtiff (BSD-like) | `tiff.h`, `tiffio.h`, `tiffvers.h`; `tiffconf.h` from `tiffconf.h.cmake.in` |
| giflib | 5.2.2 | `giflib-5.2.2.tar.gz` (sourceforge.net/projects/giflib) | `be7ffbd0...d5fb` | MIT | `gif_lib.h` |
| D-Bus | 1.16.2 | `dbus-1.16.2.tar.xz` (dbus.freedesktop.org) | `0ba2a1a4...b7e2` | AFL-2.1 or GPL-2.0-or-later (we use AFL-2.1) | `dbus/dbus*.h` (public ones); `dbus-arch-deps.h` from `dbus-arch-deps.h.in` |
| zlib | 1.3.1 | `zlib-1.3.1.tar.xz` (GitHub release, madler/zlib) | `38ef96b8...3e32` | Zlib | `zlib.h`; `zconf.h` from `zconf.h.in` |

Full hashes are in `pins.tsv`. Where each hash comes from:

- Compared with a checksum file that the project publishes next to the archive: fontconfig 2.16.0 and D-Bus 1.16.2 (`.sha256sum`, kept
  beside the archives while this was checked). Both files come from the server that serves the archive, so this guards against a damaged
  download, not against a replaced archive. No OpenPGP signature was verified for any package.
- Only recorded after an https download, with no upstream checksum or signature to compare: libpng, FreeType, libjpeg-turbo, libtiff,
  giflib and zlib. For these the pin proves that later downloads are the same bytes as the first one, nothing more. (A checksum was
  looked for on 2026-12-28 on zlib.net and as `tiff-4.7.0.tar.xz.sha256` at download.osgeo.org, and not found.)

Every run checks the pins; a mismatch deletes the archive and stops the build (`host_prefix_test.sh` tests this). The prefix is never to be used for a shipped binary: it holds headers
under their own licences, which `PROVENANCE.md` of a release must then list.

## Generated headers

`genhdr.py` fills the templates of the archives (it does not run `configure` or CMake of an archive). The values are the upstream
defaults of a 64-bit, little-endian Unix build, as a Linux distribution builds them:

- `jconfig.h`: `JPEG_LIB_VERSION 62`, arithmetic coding and SIMD on (the libjpeg-turbo CMake defaults).
- `tiffconf.h`: C99 fixed-width types, `TIFF_SSIZE_T int64_t`, zlib and JPEG support on, no JBIG, LERC or libdeflate.
- `dbus-arch-deps.h`: `long` for 64 bits, `int` for 32, `short` for 16, `DBUS_SIZEOF_VOID_P 8`.
- `pnglibconf.h`, `ftoption.h`, `ftmodule.h`, `tiffvers.h`: the files the releases ship; `zconf.h`: `./configure` output (unistd.h present).

`host_prefix_test.sh` checks these values, and that no `@VAR@` or `#cmakedefine` is left.

## Layout and names

`include/` and `lib/` are an ordinary install prefix. The dylibs carry the install names the `wrap_elf()` wrappers of Linux Darling have
(`/usr/lib/native/lib<name>.dylib`, `src/native/CMakeLists.txt`), and `/usr/lib/libz.1.dylib` for zlib, so that a program linked against the
prefix names what a guest root will hold. They depend on `/usr/lib/libSystem.B.dylib` and nothing else, are linked against the link stub of
our private libSystem (`libsystem/libSystem.tbd`, `libSystem_x86_64.tbd`, or `LS_TBD_ARM64`/`LS_TBD_X86_64`), and use no Apple SDK header.

## Gaps found in our private libc headers (`libsystem/libc/include`)

All eight public header sets compile for arm64 and x86_64 with `-nostdinc` and our libc. One gap: `time.h` has no `struct tm`, so `png.h`
(`png_convert_from_struct_tm`, `png_convert_to_rfc1123_buffer`) declares it inside a prototype and clang warns (`-Wvisibility`). Nothing
that cocotron uses is affected, and the test programs build with that warning off. `jpeglib.h` needs `<stdio.h>` before it (as in every
libjpeg release): the same holds on Linux.
