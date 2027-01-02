# fwbuild: dylibs and frameworks from a library's own CMake source lists

SPDX-License-Identifier: GPL-3.0-only

`fwbuild.py` builds guest dylibs (arm64, or x86_64 with `--arch x86_64`), frameworks and host tools. The source list is what CMake computes for the library's
own `CMakeLists.txt` (see below), so upstream changes flow in and a change shows as a diff of the committed lists. A `macos.cfg` carries
what CMake keeps elsewhere.

```sh
fwbuild.py [--arch ARCH] --libsystem DIR --darling-cmake DIR --libc-include DIR [--libc-include DIR]... --out OUT [--dep NAME=PATH] [--var NAME=PATH] LIBDIR[::CFG]...
```

- `--libsystem` and `--libc-include` are required and have no default: the libSystem root (`libSystem.tbd`, linked with `-lSystem`)
  and the C headers are inputs, so the private libSystem can later be replaced by Darling's upstream libc.
- `HOST_ARCH` (default: `host/host_arch.sh`) is the architecture of `kind = tool` with `arch = host`; it does not change the guests.
- `--arch` is the guest's architecture, arm64 by default. `@ARCH@` in any cfg value is that name, for a target such as `AppKit_@ARCH@`.
  Give each architecture an output directory of its own: objects of two architectures have the same names.
- Libraries build in the order given. `--dep` names prebuilt dylibs or `.tbd` files that a `deps` key lists; `--var` defines `@NAME@`
  in cfg values (`@LIBDIR@`, `@OUT@`, `@LS@` are always defined).

## CMake is the reader
`capture.py` writes a throwaway top-level project (`cmake_minimum_required(3.13)`, `project(fwcap NONE)`), configures it with
`-DCMAKE_SYSTEM_NAME=Linux` (the real build's host identity; `APPLE` is unset), runs the root's `include(architecture)` and
`generate_architecture()` for the guest's architecture, includes Darling's own `cmake/` modules (`--darling-cmake`), `add_subdirectory`s the library and reads
the cfg's `target` with `get_target_property(SOURCES / SOURCE_DIR)`. The configure stops at a fixed `FATAL_ERROR`, so nothing is ever
generated, and the real macros (`add_framework`, `add_separated_framework`, `add_circular`, `add_backend`) parse their own arguments.
Relative entries resolve against `SOURCE_DIR`, `$<TARGET_OBJECTS:t>` expands through `t`'s sources, any other `$<` fails, and an entry in the
build directory or in the throwaway project fails. A source listed twice keeps its first copy. Route taken: the real modules configure,
so no signature-only copy of the macros exists; `tests/.../gt_defs.cmake` is a test-only reference with a drift check against them.

What cannot be repeated fails loud: any CMake error, including the ones CMake carries on after (`include()` of a missing file);
`find_package` and `pkg_check_modules` unless `allow = find_package(NAME) : reason`; `cmake_language()` and
`if()` on `CMAKE_SOURCE_DIR`/`CMAKE_BINARY_DIR` in a library file; `project()` with arguments. `project()` and `enable_language()` run no
compiler. `remove_sdk_framework` and `generate_sdk_framework` are stubs (with `REGENERATE_SDK` set they would delete below the top directory). configure runs with
`--warn-uninitialized --check-system-vars` and an empty environment, and any warning attributed to a library file fails.
A bare name in an `if`/`elseif`/`while` of a library file that is neither defined when the library starts, nor set by the library, nor
given with `set` or `off` was silently false, so it fails (`if(DEFINED ENV{X})` and `$CACHE{X}` included).
The committed lists were made with the cmake version in `tests/.../real/expected/CMAKE_VERSION`; a different cmake may change them, and
`fwbuild_real.sh` warns when it runs under another version. `execute_process` and `cmake_host_system_information` in a library file fail unless
`allow = execute_process : reason`, and `CMAKE_VERSION` or `CMAKE_ROOT` in a captured source fails. A bare right operand of a comparison other
than `MATCHES` is checked (the source text decides whether it was quoted); a quoted one is a literal.
Warnings from Darling's own `cmake/` are pinned per file and variable in `module_warnings.txt`; a new one fails.
Every file the configure reads counts as the library's (an `include()` from outside its directory too), except Darling's `cmake/`, CMake's own
and the capture's. A second configure with `--trace-expand` refuses `EXISTS`, `IS_DIRECTORY` and `file(GLOB)` below the throwaway top
directory (through any variable), `if(TARGET t)` for a target the library did not create, and `get_property(GLOBAL)` of a property it did not
set; `if()` on `CMAKE_PROJECT_NAME` fails, an `off` name that is defined and true here fails, an object library with a generator expression in
its sources is not flattened, and a relative `add_custom_command(OUTPUT)` file counts as a build directory entry.
A variable that Darling's root, `src/CMakeLists.txt` or a parent CMakeLists.txt of the library defines (`set`, `option`, `list` output), used as an
argument of any command in the library's files with no value given by the capture or the library, fails (composed names too: the trace is
expanded); `set` or `off` with a reason in macos.cfg resolves it. `if(TARGET t)` and `get_property(GLOBAL)` for something the library did not
create are lifted by `off = t : reason`, `allow = target(t) : reason` (a stub target is created) and `allow = global_property(NAME) : reason`.
`allow = exists(RELPATH) : reason` lifts the refusal of an `EXISTS` test on a path that ends with RELPATH, for a test that decides only a target
other than the one that is built.
The target is the slice target of the guest's architecture (`CoreFoundation_arm64`, or `CoreFoundation_@ARCH@` for every one), which holds the object library's sources, so framework OBJECTS are included.
`set = NAME=VALUE... : reason` values are data; an empty value is `TP-UNSET-NAME`, and a source containing that fails.
### Known limits
In these cases a list can differ from the real build's without an error. None was found in a `CMakeLists.txt` under Darling's `src/`.
- A parent variable the capture does not know about. Parent files are searched for `set`, `option` and `list` commands; they are not run.
  So a bare read of a name goes unnoticed when a parent gets it from a file it includes, from `PARENT_SCOPE` in a function or a sibling
  directory, or from `string()`.
- A lookup in Darling's root directory, which is empty here, through `include(... OPTIONAL)`, `aux_source_directory`, `find_file`,
  `find_path` or `IS_NEWER_THAN`.
- A `find_program` result copied with `set` and then tested: it depends on the machine that runs the capture.
- A variable set only inside a function and read outside it.
- The right-hand side of `MATCHES`, which is a pattern and is not checked.
- A `set`, `off` or `allow` whose stated reason is wrong. Reasons are required, not verified.

Tests: `fwbuild_real.sh` (the committed ordered lists for CF, Foundation, AppKit, CoreGraphics, Onyx2D and ICU at their pins) and
`fwbuild/adv_*.txt` (every list also equals a plain CMake configure).

## macos.cfg
`[library]` keys: `name`, `kind` (dylib, framework, tool), `arch` (guest for dylib and framework, host for tool), `version`, `target` (the
CMake target whose SOURCES are built, for example `CoreFoundation_arm64`), `set`, `off`, `allow`, `install_name`, `current_version`,
`compat_version`, `define`, `include`, `sysinclude` (before the C headers, for libc++), `cflags`, `cxxflags`, `objcflags`
(Objective-C and Objective-C++ sources only, for what a CMakeLists.txt sets on its `.m` and `.mm` files), `ldflags`, `exports`,
`deps`, `reexport`, `plist KEY=VALUE`, `resource SRC > DEST` (DEST stays inside Resources and cannot replace the generated Info.plist),
`exclude PATH : reason`, `add PATH : reason`, `file PATH : lang=... flags=...` (the path must be a built source), `upward NAME...`.
`set`, `off` and `allow` need a reason. `[bundle NAME]`: `source`, `dest`, `executable`, `plist`, `ldflags`; built as a SHARED dylib (as
upstream `add_backend`) inside the framework's Resources, with its install name at that path.

## Frameworks and two-pass links
Placed by install name: `OUT/root/<install path>/<Name>.framework/Versions/<v>/{<Name>,Resources/Info.plist}` (PrivateFrameworks and
nested frameworks included), `Versions/Current`, top-level `<Name>` and `Resources` links.
`upward = U1 U2` on a library L whose upper libraries link against L: L links against a `.tbd` of each, made from a scratch link of that
library's objects (`-upward_library`), they link against L, L is relinked against the real ones, and the build fails unless both passes of L export the
same symbols and U's exports match its `.tbd`. A link that fails on undefined symbols writes `OUT/work/<name>/missing-symbols.txt`.

Tests: `tests/mldr/macos/fwbuild_test.sh` (layout, the adversarial cases, incremental builds, two-pass cycles, a non-default libSystem root, host tool, Rosetta, mutations) and `fwbuild_real.sh`.
