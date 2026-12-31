# host_prefix: stand-in libraries for cocotron on a macOS host

`build.sh OUT` writes `OUT/prefix`, an ordinary install prefix (`include/`, `lib/*.dylib`, `lib/pkgconfig/*.pc`, arm64 + x86_64) with
the names of png, freetype, fontconfig, jpeg, tiff, gif, dbus and zlib. cocotron's AppKit, CoreGraphics, Onyx2D and CoreText can then
configure against it on a macOS host. Nothing has been linked against it yet. The libraries only exist to link: each function
aborts with `host_prefix stub: NAME`, except the 16 fontconfig functions in `decisions.tsv`, which answer as a start without fonts
needs. Real libraries replace them later. `PROVENANCE.md` lists the pinned header sources.

## Using it from CMake (`-DDARLING_HOST_PREFIX=OUT/prefix`)

The search limits that keep Homebrew and the SDK out (`CMAKE_PREFIX_PATH` and `CMAKE_FIND_ROOT_PATH` set to the prefix, the system and
environment paths off, find modes `ONLY`) have consequences that the caller has to handle:

- CMake finds no compiler by itself, and `find_program` misses python3, flex and bison. Every compiler and build tool must be named
  (`CMAKE_C_COMPILER`, `CMAKE_OBJC_COMPILER`, `Python3_EXECUTABLE`, `FLEX_EXECUTABLE`, `BISON_EXECUTABLE`, ...). The test's probe names
  clang for C and OBJC.
- `find_path`, `find_library` and `find_package` stay inside the prefix, but `check_include_file`, `check_library_exists` and the
  other probes that compile still see the macOS SDK. Probes and compiles need `-nostdinc` or a sysroot of their own.
- `PKG_CONFIG_LIBDIR` (to `OUT/prefix/lib/pkgconfig`) must be set for every configure run, by the caller's environment. A
  `set(ENV{PKG_CONFIG_LIBDIR} ...)` in a CMake file is not kept in the cache, so a later configure that starts from the cache would read
  the system's pkg-config files again.
- The prefix has no X11 and no OpenGL. AppKit and CoreGraphics ask for them even when only a macOS backend is built; they become
  optional only with a change to their CMakeLists.txt (an option `DARLING_X11_BACKEND`, default ON, that leaves Linux builds unchanged).

## What a program linked against it cannot do

- Any menu item aborts. `AppKit/NSMenu.subproj/NSMenuItem.m:131` makes the image NSMenuCheckmark, which decodes a PNG at once and
  reaches `png_create_read_struct`. The same holds for any PNG, JPEG, TIFF or GIF artwork or icon: no menus and no icons before the
  real libraries.
- A guest root must not contain `/usr/share/darling/fonts/Inter` (`src/fonts/CMakeLists.txt` installs it on master). The first
  system-font lookup (`systemFaces()` in `Onyx2D/O2Font_freetype.m`) would open it and abort in `FT_Init_FreeType`. `build.sh` refuses
  a root named in `DARLING_ROOT` that has it.
- Registering a font file answers "unrecognized" (`O2FontRegisterFontFile`, `Onyx2D/O2Font_freetype.m:560`: the configuration is
  NULL). Fonts made from data (`newMemoryFace`) abort in `FT_Init_FreeType`. Looking a font up by name finds nothing (`No font found
  for name`), and listing families gives an empty set.
- `FT_Init_FreeType` aborts, although `O2FontSharedFreeTypeLibrary` handles a failure. It is also called by the path stroker
  (`Onyx2D/O2Path.m:724`), where a failure would give an empty path without a message. Making it fail needs `FT_New_Face` to fail too.

## Tests

`tests/mldr/macos/host_prefix_test.sh` takes `HP_OUT`, `COCOTRON` and `DARLING` (see its header). Without `DARLING` and `COCOTRON` the
check that compiles real cocotron files (`tests/mldr/macos/host_prefix/cc.sh`: one architecture, arm64, against Darling's headers; it
needs the header submodules of the Darling checkout, ICU included) does not run, and the last line of the suite says so. The full suite including all 22 mutations peaks at 236 MiB (each rebuilt mutant adds about 80 MB until deleted).
The stand-in headers and `FcFontSet` stubs assume 64-bit LP64 guest architectures (`arm64`, `x86_64` in `targets.tsv`).
Serialise the heavy runs of a shared machine with a lock.
