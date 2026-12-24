# PowerPC cross toolchain for `DARLING_PPC`

`cmake/darling_ppc.cmake` compiles the ppc slice with a GCC cross toolchain
(`powerpc-apple-darwin8-*`) and links it with Darling's own ld64. This directory builds that
toolchain from source, so CI does not need a prebuilt one.

Provenance: own scripts and patches; GNU GCC and the cctools-port submodule (`src/external/cctools-port`) are
the only inputs. No Apple code or binaries.

## Stages

```
tools/ppc-toolchain/build.sh fetch cctools sysroot gcc-final normalise
tools/ppc-toolchain/smoke.sh
```

| Stage        | Does                                                                                       |
|--------------|--------------------------------------------------------------------------------------------|
| `fetch`      | downloads `gcc-$GCC_VERSION.tar.xz` and checks its sha256 and sha512 against `versions.env` (the GCC stages unpack it and apply `patches/*.patch`) |
| `cctools`    | builds `libobjc2 libstuff libmacho ar as misc otool ld64` from the pinned cctools-port      |
| `gcc-stage1` | builds a C-only GCC and a static `libgcc.a` against that assembler and linker; the final stages do not use it, it is the smallest proof of the first two |
| `sysroot`    | copies the in-tree SDK headers and `cmake/ppc/include` into `$PREFIX/sysroot` and adds stub `libSystem.B.dylib`, `crt1.o`, `dylib1.o`, `bundle1.o` |
| `gcc-final`  | builds GCC for C, C++, Objective-C and Objective-C++ with the shared `libgcc_s.1.1.dylib` and `libstdc++.6.dylib` (`all-gcc all-target-libgcc all-target-libstdc++-v3`, no libobjc: Darling has objc4) |
| `normalise`  | sets the install names to `@executable_path/<name>`, strips the host binaries, writes `$PREFIX/manifest.txt` |

`build.sh sysroot-submodules` prints the submodules that the sysroot stage needs checked out (the SDK headers are
symlinks into them: xnu, libc, icu, objc4, libpthread and about 65 more, found from the links themselves; check them
out with `--recursive`, as some of their files are links into submodules of their own).
`test-guards.sh` runs the negative tests of the guards, the stage prerequisites and the checksum. `smoke.sh` checks
the final toolchain (`smoke.sh stage1` the stage 1 output): C, C++ (`<vector>`), Objective-C and Objective-C++
hello files compile, an executable and dylibs link, `otool` shows the install names, the layout has exactly one
`include/c++/<version>`, the files match the manifest, `nm -u` of the two GCC runtime dylibs stays within
`undefined-symbols.allow`, and a CFString literal that is not ASCII is stored as UTF-16 (see Patches).

## Patches

The GCC stages apply `patches/*.patch` in name order to the unpacked sources. The tree records which patches it has,
and a stage refuses a tree that was patched with others (remove it and run again); the `gcc-final` build directory
name includes the patches' digest.

- `gcc-darwin-cfstring-utf16.patch`: a constant CFString literal (`CFSTR("...")`, and `@"..."` with
  `-fconstant-cfstrings`, the default) whose characters are not all ASCII is stored the way Apple's compilers store
  it: as NUL-terminated UTF-16 in the target's byte order in `__TEXT,__ustring`, with the Unicode flag (`0x7d0`
  instead of `0x7c8`) in the CFString's info word and the length counted in UTF-16 units. Unpatched GCC stores the
  UTF-8 bytes as an 8-bit string, which CoreFoundation reads as other characters (`â€œ` for a curly quote). A
  literal that is not valid UTF-8 is still stored as 8-bit bytes, with GCC's "non-ASCII character in CFString
  literal" warning; valid UTF-8 no longer warns. The UTF-16 data gets linker-visible `l` labels, so that ld64 splits
  `__ustring` into one atom per string (it coalesces CFStrings by the atom they point to). A string with an embedded
  U+0000 goes to `__TEXT,__const` instead, as ld64 would split it in two. `cmake/darling_ppc.cmake` warns at
  configure time when `DARLING_PPC_TOOLCHAIN` lacks this, and `smoke.sh` checks it.

## The stub libSystem

The sysroot's `libSystem.B.dylib` exports nothing, so the GCC build links with `-undefined dynamic_lookup` and every
configure probe that only links finds its function. The libraries that result import their libc, pthread and dyld
functions from libSystem at load time; `undefined-symbols.allow` lists exactly those imports, and `smoke.sh` fails
on a new one. The stub is a placeholder with the right install name for the link, not a model of what Mac OS X 10.5
exported: functions that 10.5 lacks are found by the probes too, and Darling's own libSystem supplies them at run
time. The fallback, if a probe turns out to depend on a symbol being absent, is a cache override for it; building
against Darling's own ppc libSystem instead would need the slice that this toolchain builds.

The GCC stages are built with `-include cmake/ppc/darling-gcc-compat.h`, the header the ppc slice itself is compiled
with, because the SDK headers are written for clang.

## Pins

- GCC: `versions.env` holds the version and both checksums.
- cctools-port: the superproject gitlink of `src/external/cctools-port`. `build.sh` refuses to run if the
  checkout is at another commit or has local modifications, so there is no second pin to forget.

### Where the GCC checksums come from

The sha256 and sha512 were computed from the tarball fetched by hand into `~/opt/ppc-dl` (the sha256 was
re-checked against that copy). `gpg --verify` of its detached `.sig` against the `gnu-keyring.gpg`
published next to the release reported a good signature by RSA key
`7F74F97C103468EE5D750B583AB00996FC26A641`, made on 2026-08-07, with trust "unknown" (no web of trust
was consulted). That fingerprint comes from the signature gpg verified, not from a web page. The keyring
was fetched from the same origin as the tarball (ftp.gnu.org), so the check is weak: it catches a
corrupted or swapped mirror, not a compromised origin. CI checks the pinned hashes only and does not
verify the signature.

To bump GCC, download the new tarball and its `.sig`, verify the signature against a keyring you trust,
and put the new version and hashes in `versions.env`.

## Guards

Each stage refuses to start without free disk on both the work and the prefix directories (500 MB for
`fetch` and `sysroot`, 1000 MB for `cctools`, 3000 MB for `gcc-stage1`, 6000 MB for `gcc-final`, 200 MB for `normalise`) and, for
`cctools`, `gcc-stage1` and `gcc-final`, 4096 MB of available memory. GCC and
cctools are built with host `-O2 -g0` to keep the build tree small (about 220 MB for GCC stage 1).

## Configuration

`PPC_TC_PREFIX` (default `$HOME/ppc-toolchain`), `PPC_TC_WORK` (`$HOME/ppc-toolchain-work`),
`PPC_TC_JOBS` (`nproc`), `PPC_TC_CCTOOLS_PORT` and `PPC_TC_REPO` (the checkout that supplies the SDK headers, `cmake/ppc`
and the cctools-port pin; default the one the script is in). GCC bakes the prefix in, so a cached toolchain must
be restored to the path it was built in.

Host packages: `build-essential clang libbsd-dev uuid-dev libgmp-dev libmpfr-dev libmpc-dev curl xz-utils`
(cctools-port only builds with clang; GCC stage 1 uses the host gcc).
