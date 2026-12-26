# Third-party material in this repository

Submodules under `src/external` carry their own licences, as noted within each of them. Material
that is part of this repository itself and not under the GNU GPL 3.0 is listed here.

## Nimbus Sans (URW++ base 35 fonts), `src/fonts/nimbus-sans`

- Copyright 2014 by (URW)++ Design & Development.
- Source: <https://github.com/ArtifexSoftware/urw-base35-fonts>, commit
  3c0ba3b5687632dfc66526544a4e811fe0ec0cd9; the four faces Regular, Bold, Italic and Bold Italic of
  Nimbus Sans, unmodified.
- Licence: GNU Affero General Public License version 3 with a special exception for embedding the
  fonts in Postscript or PDF documents (`src/fonts/nimbus-sans/COPYING` and `LICENSE`). The fonts
  are separate data files, not linked into any Darling program.
- Use: at build time `src/fonts/make-helvetica-neue.py` makes `HelveticaNeue.ttc` from them, a
  renamed derivative that is installed as `/System/Library/Fonts/HelveticaNeue.ttc` in the prefix,
  with the licence texts and `src/fonts/HelveticaNeue-NOTICE.txt` under
  `usr/share/licenses/darling-helvetica-neue`.

## Adwaita icon theme, `src/Finder/Finder.iconset` and `src/DiskImageMounter/DiskImageMounter.iconset`

- Copyright the GNOME Project, <https://www.gnome.org>.
- Source: adwaita-icon-theme 51.0, <https://gitlab.gnome.org/GNOME/adwaita-icon-theme>; the icons
  `places/folder` (Finder) and `devices/drive-removable-media` (DiskImageMounter), rendered with
  `rsvg-convert` at each size of the iconset.
- Licence: GNU LGPL version 3, or Creative Commons Attribution-Share Alike 3.0 United States
  (`src/Finder/COPYING.Adwaita`, `src/DiskImageMounter/COPYING.Adwaita`).
- Use: the build makes each application's `.icns` from its iconset, installed in the application
  bundle in the prefix. The same images are installed on the host in the hicolor icon theme as
  `org.darlinghq.Darling.Finder.png` and `org.darlinghq.Darling.DiskImageMounter.png`.

## Adwaita icon theme, `src/external/cocotron/AppKit/SystemSymbols` and `SystemImages`

- Copyright the GNOME Project, <https://www.gnome.org>.
- Source: adwaita-icon-theme, <https://gitlab.gnome.org/GNOME/adwaita-icon-theme>. The 54 SVG files
  in `SystemSymbols` are unmodified copies of its symbolic icons; the PNG files in `SystemImages` are
  icons of it rendered with `rsvg-convert` (the versions are listed in its `COPYING.Adwaita`).
- Licence: GNU LGPL version 3, or Creative Commons Attribution-Share Alike 3.0 United States
  (`COPYING.Adwaita` in each of the two directories).
- Use: AppKit draws the system symbols (`NSImage` with a symbol name) that have no drawing of their
  own from the SVG files, and uses the PNG files as the standard system images (folder, computer,
  trash, generic document icons and so on). Both are installed in the AppKit framework resources
  together with their `COPYING.Adwaita`.

## ASTC reference vectors, `src/libtexturecodec/tests/vectors` and `vectors-random`

- What: test data that is output of the astcenc 5.7.1 release binary
  (<https://github.com/ARM-software/astc-encoder>, licence Apache-2.0), run unmodified as a black box
  on synthetic inputs made by the scripts in `src/libtexturecodec/tools` (no third-party content): the
  `.astc` and `.rgba` files of `vectors` are its compression and decompression, and `vectors-random`
  holds our own random blocks with the hash of its decompression. Its source code was not read and
  none of its code or binary is in this repository. The URL of the release zip and the sha256 of the
  zip and of the binary are in `src/libtexturecodec/PROVENANCE.md`.
- Licence: no copyright holder or year is claimed for the files. Whether Apache-2.0 section 4
  requires the licence text of the tool to be shipped with output of this kind is an open question
  for the maintainers (`src/libtexturecodec/maintainer-question.md`, item 13); the licence text is not
  copied here.
- Use: test inputs of the ASTC decoder and of `tests/src/imageio_astc_source.c`; not linked into or
  installed with any Darling program.

## swift-crypto and what it vendors, `src/external/swift-crypto`

`CryptoKit.framework` is compiled from a checkout of apple/swift-crypto (the submodule) by the overlay in
darling-swift (`overlays/CryptoKit`). The submodule holds the pristine upstream files; the build changes a copy of
the Swift files as `overlays/CryptoKit/DARLING-CHANGES.md` lists. The licence texts are `LICENSE.txt` and `NOTICE.txt`
at the top level of the submodule; the table of components and their evidence is `overlays/CryptoKit/NOTICE.md` in
darling-swift.

- swift-crypto 5.1.2, commit `3280a5f72874d2f73bf25551bbb64f524c76d834`, <https://github.com/apple/swift-crypto>.
  Licence: Apache-2.0. Copyright: the SwiftCrypto Project (`NOTICE.txt`).
- BoringSSL as vendored by swift-crypto (`Sources/CCryptoBoringSSL`), commit
  `0226f30467f540a3f62ef48d453f93927da199b6`. Licence: Apache-2.0; the OpenSSL-derived files carry the OpenSSL
  Project Authors' Apache-2.0 header. It includes assembly generated from Perl scripts that carry the same
  header. Two files say they adapt public-domain SUPERCOP code.
- fiat-crypto as used by BoringSSL (`third_party/fiat`). Licence: Apache-2.0, per BoringSSL's
  `third_party/fiat/LICENSE` at the commit above.
- XKCP (`Sources/CXKCP`). Licence: CC0-1.0 for 13 of its 17 sources. `FIPS202-opt64/brg_endian.h` is Copyright
  (c) 1998-2008 Brian Gladman, Worcester, UK, under a BSD-style licence whose clause 2 requires binary
  distributions to include its notice; the full text is quoted in `overlays/CryptoKit/NOTICE.md`.
- Use: linked into the built `CryptoKit.framework`. Whether the licence texts and `NOTICE.txt` are installed with
  the framework, as the Helvetica Neue entry above does, is an open question for the maintainers.

## PipeWire and libspa headers, host/runtime dependencies of optional PipeWire backend

- What: The optional PipeWire camera/audio/screen-capture backend links at build/runtime against host-installed PipeWire/libspa libraries and uses their public headers during compilation (`libpipewire-0.3`, `spa-0.2`). No PipeWire/libspa source code is vendored in this repository.
- Upstream: PipeWire, <https://gitlab.freedesktop.org/pipewire/pipewire>.
- Licence: PipeWire is distributed under the MIT license; libspa headers/code in PipeWire are also MIT-licensed. Exact installed versions and license texts are provided by the host distribution packages used to build/run the backend.
- Use: Optional backend integration only. Builds without PipeWire development/runtime libraries disable this backend. Distributions packaging Darling with PipeWire enabled should include the corresponding PipeWire/libspa copyright and license notices from their packages.
- HDR note: HDR screen/camera capture negotiates PipeWire raw video formats/colorimetry (e.g. P010/PQ/BT2020) only when supported by the linked runtime (PipeWire >= 1.6 gate in code). No PipeWire source is vendored; behavior depends on host PipeWire/libspa and compositor/portal capabilities.

## System sounds, `src/sounds`

- Author: Kenney, <https://www.kenney.nl>.
- Source: the "Interface Sounds" pack 1.0, <https://opengameart.org/content/interface-sounds>
  (also at <https://kenney.nl/assets/interface-sounds>); 14 of its files, converted to AIFF with
  ffmpeg and renamed (the mapping is in `src/sounds/SOURCES.txt`).
- Licence: Creative Commons Zero 1.0, <http://creativecommons.org/publicdomain/zero/1.0/>
  (`src/sounds/LICENSE-Kenney-Interface-Sounds.txt`). Crediting is not required.
- Use: installed as `/System/Library/Sounds/<Name>.aiff` in the prefix, where `+[NSSound
  soundNamed:]` finds them, with the licence text and `SOURCES.txt` under
  `usr/share/licenses/darling-system-sounds`.

## 32-bit PowerPC slice (`DARLING_PPC`), several repositories

Material of the opt-in ppc slice that is not Darling's own work. Everything else in the slice was written for Darling or
is Darling's own sources built for ppc.

- **GCC runtime libraries**: the ppc `libstdc++.6.dylib` and `libgcc_s.1.1.dylib` shipped by `src/external/libstdcxx` are the
  libraries of the GCC 16.2.0 powerpc-apple-darwin8 cross toolchain, unmodified except for install names and dependency
  paths. Licence: GNU GPL version 3 or later with the GCC Runtime Library Exception 3.1 (source:
  <https://ftp.gnu.org/gnu/gcc/gcc-16.2.0/>; see `GCC-RUNTIME-LICENSE.md` in that repository). They are installed with the
  slice and not linked into other code.
- **Apple Public Source License 2.0 releases used as material** (apple-oss-distributions, the Mac OS X 10.5 era), files
  copied with their licence headers kept:
  - `Libc-498.1.7`: `ppc/sys/{setjmp,_setjmp,longjmp,_longjmp}.s` and `_setjmp.h`, in `src/external/libplatform/src/setjmp/ppc/`
    (the includes changed).
  - `xnu-1228.15.4`: `osfmk/mach/ppc/{boolean,exception,kern_return,ndr_def,processor_info,rpc,thread_state}.h` and
    `osfmk/ppc/cpu_capabilities.h`, in `src/external/xnu`; the macro vocabulary of `libsyscall/custom/SYS.h` was read
    and rewritten for Darling's entry points.
  - `architecture-229`: `ppc/{alignment,ansi,asm_help,basic_regs,byte_order,cframe,fp_regs,limits,macro_help,pseudo_inst,reg_help}.h`,
    in `src/external/architecture` (and the SDK headers under `Developer/`).
- Releases that were only read, from which nothing was copied: `Libsystem-111.1.4` (the shape of the 10.5 libSystem),
  `objc4-371.2` (the ppc register use and `marg_list` layout, for the newly written `objc-msg-ppc.s`), `CF-476.18` (which
  functions existed on 10.5) and `dyld-96.2`.

## FEX, `src/startup/mldr/emu/fex/darling_fexcore_*` and the `libdarling-fexcore.so` shim

- Copyright (c) 2019 Ryan Houdek <Sonicadvance1@gmail.com>.
- Source: <https://github.com/FEX-Emu/FEX>, commit 8e95a994a.
- Adapted into this repository: `darling_fexcore_signals.cpp` and `darling_fexcore_sigframe.cpp` (from
  `Source/Tools/LinuxEmulation/LinuxSyscalls/SignalDelegator.cpp` and
  `SignalDelegator/GuestFramesManagement.cpp`: guest signal frame setup and restore, the host context
  saved around a guest handler, signal deferral), `darling_fexcore_sigstack.cpp` (the per-thread host
  signal stack that a handler finds its thread from, after `SignalDelegator::RegisterTLSState`) and
  `darling_fexcore_adapter.cpp` (the call-return stack and GDT setup of a new thread, after
  `Source/Tools/LinuxEmulation/LinuxSyscalls/ThreadManager.cpp`). The reset of the call-return stack
  pointer when it faults on a guard page, in `darling_fexcore_signals.cpp` and `emu_signal_checks.h`, is
  after `SyscallHandler::HandleSegfault` in `Source/Tools/LinuxEmulation/LinuxSyscalls/SyscallsSMCTracking.cpp`.
- Compiled into the shim from the FEX tree it is built against, unmodified: FEXCore's static libraries,
  `FEXCore/Source/Utils/AllocatorHooks.cpp`, `Source/Common/HostFeatures.cpp`, `Source/Common/CPUInfo.cpp`,
  `Source/Common/Linux/LinuxVersion.cpp`, and the headers `Source/Tools/LinuxEmulation/ArchHelpers/MContext.h`
  and `UContext.h`. FEXCore links FEX's bundled cephes (BSD, `External/cephes/LICENSE`) and Berkeley
  SoftFloat 3e (BSD 3-clause, notice in its source files).
- Shipped: a build with `-DWITH_FEXCORE=ON` installs this file, FEX's `LICENSE` and cephes' `LICENSE`
  under `usr/share/licenses/darling-fexcore` in the Darling prefix, next to the shim's package contents.
- Licence: MIT:

  > Permission is hereby granted, free of charge, to any person obtaining a copy of this software and
  > associated documentation files (the "Software"), to deal in the Software without restriction,
  > including without limitation the rights to use, copy, modify, merge, publish, distribute,
  > sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is
  > furnished to do so, subject to the following conditions:
  >
  > The above copyright notice and this permission notice shall be included in all copies or
  > substantial portions of the Software.
  >
  > THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT
  > NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
  > NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES
  > OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
  > CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

## dlmalloc, `src/startup/mldr/emu/dlmalloc/malloc.c`

- What: Doug Lea's malloc, version 2.8.6, unmodified. mldr compiles it into `emu/emu_lowheap32.c`, which configures it
  to take its memory from the i386 guest allocator below 4 GiB.
- Upstream: <https://gee.cs.oswego.edu/pub/misc/malloc.c> (SHA-256 of the imported file:
  `be7be56b40b4b31417e74e77687f9b96127ea6cae534cf236aee40a4c739508d`).
- Licence: MIT No Attribution (MIT-0). It was public domain (CC0) before Doug Lea re-licensed it in 2023.
  Copyright 2023 Doug Lea.

  > Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
  > documentation files (the "Software"), to deal in the Software without restriction, including without limitation
  > the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
  > permit persons to whom the Software is furnished to do so.
  >
  > THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO
  > THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  > AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
  > TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
  > SOFTWARE.

## Swift System, `src/external/swift-system` (submodule)

- Source: <https://github.com/apple/swift-system>, tag `1.4.0`, commit
  `c8a44d836fe7913603e246acab7c528c2e780168`.
- Copyright (c) Apple Inc. and the Swift System project authors. Apache License 2.0 with Runtime Library
  Exception (`LICENSE.txt`).
- Built as `/usr/lib/swift/libswiftSystem.dylib`. The build adapts the Mach import in a copy of
  `MachPort.swift`. The source checkout retains its original notices and the build installs
  `LICENSE.txt` under `share/licenses/darling-swift-system`.

## musl libc, the C library of the macOS private libSystem (`src/startup/mldr/macos/libsystem/libc`)

- What: the string, stdlib, ctype, stdio and printf code of musl libc 1.2.5, compiled into the private
  `libSystem.B.dylib` of the macOS port. It is fetched at build time (`libc/fetch.sh`, commit
  0784374d561435f7c787a555aeab8ede699ed298 of <https://git.musl-libc.org/git/musl>), never stored in this repository,
  and changed only by one patch (`libc/patches`) and by the platform layer in `libc/glue` and `libc/shim`.
  The `strerror` table (`libc/glue/strerror.c`) is not musl's and not copied from any platform: it is our own text (see `PROVENANCE.md`).
- Licence: MIT. Copyright (c) 2005-2020 Rich Felker, et al. `src/stdlib/qsort.c` (smoothsort) is Copyright (C) 2011 by
  Valentin Ochs under an MIT-style licence stated in the file. A binary that contains this code must carry the notice below.

  > Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
  > documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
  > rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit
  > persons to whom the Software is furnished to do so, subject to the following conditions:
  >
  > The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
  > Software.
  >
  > THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
  > WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
  > COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
  > OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

## LLVM C++ runtime (`libcxxabi`, `libunwind`, `libcxx`), `src/startup/mldr/macos/{libcxxabi,libcxx}`

- What: upstream LLVM `libcxxabi` (16 sources), `libunwind` (8 sources), and `libcxx` (40 non-localization/non-filesystem sources plus headers), compiled into
  the private `libc++abi.dylib` and `libc++.1.dylib` of the macOS port with threads enabled (`-O2`, `-DNDEBUG`, zero platform SDK
  headers). Fetched at build time by `src/startup/mldr/macos/dyld-port/fetch.sh`, never vendored into this
  repository.
- Sources:
  - `darlinghq/darling-libcxxabi` commit `8c786fcaf0847348bb81ae78cc9aae586a202710`
  - `darlinghq/darling-libunwind` commit `dc0d2ed79370de632b6ef56e3719dc2b355dadf8`
  - `darlinghq/darling-libcxx` commit `df392543c42c6eb9e149331d1ed4c767f685d14e` (sparse paths `/include /src`; headers only for `libc++abi.dylib`, 40 `.cpp` sources compiled into `libc++.1.dylib`)
- Licence: Apache License v2.0 with LLVM Exceptions (`SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception`).
  Verbatim licence text copied from `darling-libcxxabi/LICENSE.TXT` is stored at
  `LICENSES/LLVM-Apache-2.0-with-LLVM-exception.txt` (`darling-libunwind/libunwind/LICENSE.TXT` and
  `darling-libcxx/LICENSE.TXT` match identically except naming `libunwind` and `The libc++ library`,
  respectively, instead of `The libc++abi library` in the Legacy LLVM License notice at line 240).
  Upstream `darling-libcxx` files `src/ryu/{d2fixed,d2s,f2s}.cpp` also carry `Boost Software License - Version 1.0`
  notices (`Copyright 2018 Ulf Adams`, `Copyright (c) Microsoft Corporation`), and `src/charconv.cpp` carries
  `Copyright (c) Microsoft Corporation` under `Apache-2.0 WITH LLVM-exception`.
- Use: `libc++abi.dylib` links alongside our GPL-3.0-only `__cxa_demangle` stub
  (`src/startup/mldr/macos/libcxxabi/cxa_demangle_stub.c`) against the private `libSystem.B.dylib`;
  `libc++.1.dylib` uses our GPL-3.0-only `libcxx/__config_site`, links against `libSystem.B.dylib`, and
  re-exports `/usr/lib/libc++abi.dylib` via `LC_REEXPORT_DYLIB`.

## SwiftUI sources, `src/external/OpenSwiftUI` and its companions (submodules)

Not part of this repository's own files; listed here because `SwiftUI.framework` is built from them
(`src/external/swift/overlays/OpenSwiftUI/README.md`). Each is a repository of the darlinghq
organisation: `main` is the upstream history, `master` is upstream plus Darling's changes as commits.

- `OpenSwiftUI`, `OpenAttributeGraph`, `OpenRenderBox`, `OpenObservation`, `OpenCoreGraphics`:
  <https://github.com/OpenSwiftUIProject>, MIT licence (`LICENSE` in each; copyright Kyle-Ye).
  OpenSwiftUI's `CREDITS.md` names the further sources it contains (Respring, MIT, and header
  material from Apple Open Source projects under the APSL).
- `swift-log`: <https://github.com/apple/swift-log>, Apache License 2.0 (`LICENSE.txt`, `NOTICE.txt`).
- `swift-runtime-headers`: a subset of the headers of <https://github.com/swiftlang/swift>, tag
  `swift-6.3.3-RELEASE`, unmodified; Apache License 2.0 with the Runtime Library Exception
  (`LICENSE.txt`).

## Dynarmic (optional ARM64 emulator backend)

- Source: <https://github.com/x86sim/dynarmic>, commit
  `e3ab5d90af011e68dbe6bcca78b95a80d6e8b35c`, pinned in `src/external/dynarmic`
  through the unmodified <https://github.com/darlinghq/dynarmic> fork.
- Dynarmic license: 0BSD. Copyright (C) 2017 merryhime <git@mary.rs>. Individual
  copyright notices and license terms are in Dynarmic's source tree.
- The x86-64 build uses Boost headers (Boost Software License 1.0), fmt (MIT),
  mcl (MIT), robin-map (MIT), Xbyak (BSD-3-Clause), Zydis (MIT), and Zycore
  (MIT). Darling uses the system fmt package. The Dynarmic repository pins
  the bundled versions of the other dependencies, and each
  dependency carries its own license and copyright notices.

## unar, lsar and XADMaster, `src/external/unar` (submodule)

- Source: <https://github.com/MacPaw/unar> (XADMaster and UniversalDetector, `darlinghq/darling-unar` is a
  fork with a CMake build for Darling). Copyright MacPaw Inc. and Dag Agren.
- Licence: GNU LGPL version 2.1 or later, compatible with the GPL 3. The parts it bundles that carry licences
  of their own, all of them built: libxad (LGPL 2.1 or later); Brian Gladman's AES code (BSD-style); Alexander
  Peslyak's MD5 (public domain); Aaron D. Gifford's SHA-2 and HMAC (BSD 3-clause); Igor Pavlov's LZMA decoder
  (public domain); WavPack (BSD, Conifer Software and David Bryant); the PMArc -pm1- handle (ISC, Simon Howard);
  the Mozilla character set detector inside UniversalDetector (MPL 1.1, GPL 2 or later, or LGPL 2.1 or later).
- Not built, for lack of a licence statement: `XADMaster/Crypto/des.c` (replaced by a small adapter on
  CommonCrypto's DES) and `XADMaster/StuffItXEnglishDictionary.c` (the dictionary of the StuffIt X "English"
  method, which therefore fails with an error). `src/external/unar/DARLING-NOTES.md` lists all of this.
- Use: `/usr/bin/unar` and `/usr/bin/lsar` in the prefix, and `XADMaster.framework` as a private framework.

## `darling-libdispatch` and `BlocksRuntime` (fetched at build time, never vendored)

- Source: <https://github.com/darlinghq/darling-libdispatch>, commit
  `820e37e0e7937d8649e384bf5804f34365ae3646`, fetched externally by `src/startup/mldr/macos/libdispatch/build.sh`
  and never checked into this repository.
- Licence: Apache License 2.0 (`LICENSE`).
- `src/BlocksRuntime/{runtime.c,data.c,Block.h,Block_private.h}` inside that checkout is part of the
  Swift.org open source project (Copyright (c) 2014 - 2015 Apple Inc. and the Swift project authors),
  licensed under Apache License 2.0 with Runtime Library Exception, compiled directly into the private
  `libdispatch.dylib`.
