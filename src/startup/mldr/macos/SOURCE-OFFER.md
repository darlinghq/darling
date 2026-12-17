# Written Source Offer for Darling macOS-Host Binaries (APSL-2.0 and GPL)

If you receive a binary distribution of Darling's macOS-host components, this
notice records where to obtain the corresponding source code under APSL-2.0
Sections 2.2(c) / 2.3 and GPL-3.0 Section 6 (valid for at least three years
from distribution of any covered GPL binary, and at least twelve months under
APSL-2.0 from initial public release or six months after a subsequent version).

## 1. Exact APSL-2.0 Source Pins and Darling Additions

Every APSL-2.0 binary (`$OUT/dyld` standalone dynamic linker; and separately, if
ever redistributed, the `cctools-port` linker/assembler tools) is built from:

| Repository / Path | Role | Exact Pinned Commit SHA | Source URL |
|---|---|---|---|
| `darlinghq/darling-dyld` | Guest `dyld` source (APSL-2.0 `APPLE_LICENSE`) | `94acd89299a124d630e202bb9b9d7e0c204d5306` | `https://github.com/darlinghq/darling-dyld.git` |
| `darlinghq/darling-libplatform` | `src/simple/{string_io,getenv}.c` (APSL-2.0) + Apache-2.0 headers | `d5342b321359e4f4a45aa6415b626e807419201f` | `https://github.com/darlinghq/darling-libplatform.git` |
| `darlinghq/darling-xnu` | Header-only sysroot (`dyld-port/fetch.sh`) | `88f3e1a5f9b24614e04d465d9144d535de4544e6` | `https://github.com/darlinghq/darling-xnu.git` |
| `darlinghq/darling-Libc` | Header-only sysroot (`dyld-port/fetch.sh`) | `522e7b8714283007e158591e97585c32cf074125` | `https://github.com/darlinghq/darling-Libc.git` |
| `darlinghq/darling-libpthread` | Header-only sysroot (`dyld-port/fetch.sh`) | `349491644e4a400592e6013a405f7592c2f574e2` | `https://github.com/darlinghq/darling-libpthread.git` |
| `darlinghq/darling-libdispatch` | Header-only sysroot (`dyld-port/fetch.sh`) | `820e37e0e7937d8649e384bf5804f34365ae3646` | `https://github.com/darlinghq/darling-libdispatch.git` |
| `darlinghq/darling-libmalloc` | Header-only sysroot (`dyld-port/fetch.sh`) | `8a3279fa18b3f2ecc26996a13f2dcc5059c570a7` | `https://github.com/darlinghq/darling-libmalloc.git` |
| `darlinghq/darling-cctools` | Header-only sysroot (`dyld-port/fetch.sh`) | `4939165c9e0b7ead460aebe4e9210f653103e60d` | `https://github.com/darlinghq/darling-cctools.git` |
| `darlinghq/darling-architecture` | Header-only sysroot (`dyld-port/fetch.sh`) | `48a4f981fa5e46116c2c481d068cf7de4ad192ce` | `https://github.com/darlinghq/darling-architecture.git` |
| `darlinghq/darling-AvailabilityVersions` | Header-only sysroot (`dyld-port/fetch.sh`) | `e28c029a8fa46fa933cbf6d6d9a1c00978c5fad1` | `https://github.com/darlinghq/darling-AvailabilityVersions.git` |
| `darlinghq/darling` | Basic headers / sysroot symlinks (`dyld-port/fetch.sh`) | `528cdac6907be47087bd49d6f2826b2bad7b89e9` | `https://github.com/darlinghq/darling.git` |
| `darlinghq/cctools-port` | Separate build/test-time toolchain only (`probes/toolchain/run.sh`) | `538a29944ca9140a32806fb7108aae1fe67b9f34` | `https://github.com/darlinghq/cctools-port.git` |

Our APSL-2.0 patches and additions applied to `darling-dyld` at build time live in the main Darling tree (`https://github.com/darlinghq/darling.git` or the draft PR branch):
- Patches: `src/startup/mldr/macos/dyld-port/patches/0001-start-glue-without-libsystem.patch`, `0002-confine-loads-to-the-root.patch`
- Runtime & shims: `src/startup/mldr/macos/dyld-port/rt/{rt.h,rt_libc.c,rt_mach.c,rt_sys.c}`, `src/startup/mldr/macos/dyld-port/shim/`, `src/startup/mldr/macos/dyld-port/shim-sdk/`
- Build scripts reproducing the exact APSL-2.0 binary: `src/startup/mldr/macos/dyld-port/{fetch.sh,sysroot.py,build.sh}`

## 2. Corresponding GPL, MIT, and BSD Sources

- Darling macOS port (`GPL-3.0-only` / `GPL-3.0-or-later`): `https://github.com/darlinghq/darling.git` (and fork `https://github.com/cristim/darling.git` during draft review).
- Non-APSL runtime dependencies fetched at pinned commits:
  - LLVM 19.1.7 (`libcxx@df392543c42c6eb9e149331d1ed4c767f685d14e`, `libcxxabi@8c786fcaf0847348bb81ae78cc9aae586a202710`, `libunwind@dc0d2ed79370de632b6ef56e3719dc2b355dadf8`), Apache-2.0 with LLVM Exception, `https://github.com/darlinghq/`
  - `musl` v1.2.5 (`0784374d561435f7c787a555aeab8ede699ed298`), MIT, `https://git.musl-libc.org/git/musl` + patches in `src/startup/mldr/macos/libsystem/libc/patches/`
  - `Zagrios/FEX` (`ea5cd565957966dd12e8404cd955861b459e332f`), MIT + BSD externals + `SoftFloat-3e`, `https://github.com/Zagrios/FEX.git`
  - `FreeBSD msun` `release/14.2.0` (`c8918d6c7412fce87922e9bd7e4f5c7d7ca96eb7`), BSD-2-Clause / SunPro permissive, `https://github.com/freebsd/freebsd-src.git` + translation tools in `src/startup/mldr/emu/fex/macos/`
  - `darlinghq/darling-dolphin-ppc` (`2abecd8f1c760292f37faed921a5844cd79efb1f`), GPL-2.0-or-later, `https://github.com/darlinghq/darling-dolphin-ppc.git` + `src/startup/mldr/emu/ppc/macos/dolphin-ppc-darwin.patch`
  - `darlinghq/darling-moira` (`e9180ba7fca147a6a47c7dd3f58640eeef3e9b0a`), MIT, submodule `src/external/moira`

Reproducible build entry points: `src/startup/mldr/macos/dyld-port/build.sh` (APSL `$OUT/dyld`), `src/startup/mldr/macos/libsystem/build.sh` (`libSystem.B.dylib`), and `src/startup/mldr/emu/{fex,ppc,m68k}/macos/run.sh`.
