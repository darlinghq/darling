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

## Adwaita icon theme, `src/Finder/Finder.iconset`, `src/DiskImageMounter/DiskImageMounter.iconset` and `src/ArchiveUtility/ArchiveUtility.iconset`

- Copyright the GNOME Project, <https://www.gnome.org>.
- Source: adwaita-icon-theme 51.0, <https://gitlab.gnome.org/GNOME/adwaita-icon-theme>; the icons
  `places/folder` (Finder), `devices/drive-removable-media` (DiskImageMounter) and
  `mimetypes/package-x-generic` (Archive Utility), rendered with `rsvg-convert` at each size of the iconset.
- Licence: GNU LGPL version 3, or Creative Commons Attribution-Share Alike 3.0 United States
  (`src/Finder/COPYING.Adwaita`, `src/DiskImageMounter/COPYING.Adwaita`, `src/ArchiveUtility/COPYING.Adwaita`).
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

## Workgroup callback ABI, `src/external/libpthread/private/pthread/workgroup_private.h`

- Source: <https://github.com/apple-oss-distributions/libpthread>, commit
  `42d026df5b07825070f60134b980a1ec2552dfee`, `private/pthread/workgroup_private.h`.
- Copyright (c) 2021 Apple Inc. Apple Public Source License 2.0. The original source notice is retained.
## Swift NaturalLanguage overlay, `src/external/swift` (submodule)

`overlays/NaturalLanguage/NLLanguageRecognizer.swift`, `NLTagger.swift` and `NLTokenizer.swift`
adapt the corresponding files from [Swift 5.2.2](https://github.com/swiftlang/swift/tree/d66af16429153d81a8f5791a6da9d9b3d4b61bc7/stdlib/public/Darwin/NaturalLanguage),
commit `d66af16429153d81a8f5791a6da9d9b3d4b61bc7`. Copyright (c) 2014–2018 Apple Inc. and the Swift project authors.
The original file headers and Apache License 2.0 with Runtime Library Exception are retained in the Swift submodule.

## Swift runtime, `src/external/swift-runtime` (submodule)

- Source: <https://github.com/swiftlang/swift>, tag `swift-6.3.3-RELEASE`, commit
  `064859e41d68596f486c5d724401cb370f260409`: the parts that `libswiftCore.dylib` is built from.
- Copyright (c) Apple Inc. and the Swift project authors. Apache License 2.0 with Runtime Library Exception
  (`LICENSE.txt` in the submodule).
- Built as `/usr/lib/swift/libswiftCore.dylib` by darling-swift (`runtime/`). Darling's changes are the commits after
  the import.

## Swift System, `src/external/swift-system` (submodule)

- Source: <https://github.com/apple/swift-system>, tag `1.4.0`, commit
  `c8a44d836fe7913603e246acab7c528c2e780168`.
- Copyright (c) Apple Inc. and the Swift System project authors. Apache License 2.0 with Runtime Library
  Exception (`LICENSE.txt`).
- Built as `/usr/lib/swift/libswiftSystem.dylib`. The build adapts the Mach import in a copy of
  `MachPort.swift`. The source checkout retains its original notices and the build installs
  `LICENSE.txt` under `share/licenses/darling-swift-system`.

## swift-protobuf, swift-collections and swift-async-algorithms, `src/external` (submodules)

- Source: <https://github.com/apple/swift-protobuf>, tag `1.33.3`, commit
  `c169a5744230951031770e27e475ff6eefe51f9d`; <https://github.com/apple/swift-collections>, tag `1.3.0`, commit
  `7b847a3b7008b2dc2f47ca3110d8c782fb2e5c7e`; <https://github.com/apple/swift-async-algorithms>, tag `1.0.4`, commit
  `042e1c4d9d19748c9c228f8d4ebc97bb1e339b0b`.
- Copyright (c) Apple Inc. and the authors of each project. Apache License 2.0 with Runtime Library Exception
  (`LICENSE.txt` in each).
- Built as the private frameworks `InternalSwiftProtobuf`, `CollectionsInternal` and `AsyncAlgorithmsInternal` by
  darling-swift. The build changes copies of some sources, as the `PROVENANCE.md` of each overlay says. The source
  checkouts retain their original notices and the build installs each `LICENSE.txt` under
  `share/licenses/darling-swift-protobuf`, `share/licenses/darling-swift-collections` and
  `share/licenses/darling-swift-async-algorithms`.

## GRDB.swift, `src/external/GRDB.swift` (submodule)

- Source: <https://github.com/groue/GRDB.swift>, tag `v5.26.1`, commit
  `dd7e7f39e8e4d7a22d258d9809a882f914690b01`.
- Copyright (C) 2015-2020 Gwendal Roué. MIT License (`LICENSE`).
- Built unchanged as the private framework `GRDBInternal` by darling-swift. The build installs `LICENSE` under
  `share/licenses/darling-grdb`.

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

## libheif, host dependency of ImageIO

- Upstream: [libheif](https://github.com/strukturag/libheif), copyright Struktur AG and Dirk Farin.
- Licence: GNU LGPL version 3, as described in [libheif's COPYING](https://github.com/strukturag/libheif/blob/v1.23.7/COPYING).
- Use: the optional native ImageIO decoder dynamically links to the host distribution's libheif. The codec plugins in that installation determine which formats are available. The host package supplies the library and its notices.

## SANE, optional host dependency of TWAIN.framework

- Upstream: [SANE Project](https://sane-project.gitlab.io/website/).
- Licence: `libsane` is GPL version 2 or later with the SANE exception; the API header `sane.h` is in the public domain.
- Use: the scanner data source of TWAIN.framework loads the host distribution's `libsane.so.1` at run time through `libdarling-sane.so`. Its declarations of the interface were written from the SANE standard. Nothing of SANE is built into or shipped with Darling.

## X.Org misc-fixed font 5x8, letters of the Apple IIgs text screen

- Upstream: [font-misc-misc](https://gitlab.freedesktop.org/xorg/font/misc-misc), file `5x8.bdf`.
- Licence: public domain. The notice in the font is "Public domain font.  Share and enjoy."
- Use: `src/frameworks/Carbon/IIgs/iigs_text_font.h` has its 95 letters from space to tilde as a table.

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


## Quesa, `src/external/Quesa` (submodule)

- Source: <https://github.com/jwwalker/Quesa>, the open-source implementation of the QuickDraw 3D API by Dair Grant,
  James W. Walker and others (`darlinghq/Quesa` is a fork with a `darling` branch that starts at the upstream
  commit d0b54800, 2019-09-24, the last one with the Mac OS (Carbon) platform layer and an OpenGL 2 renderer).
  Copyright 1999-2019 Quesa Developers.
- Licence: BSD 3-clause (`src/external/Quesa/LICENSE`); the copyright notice of every Quesa source file is kept.
- Use: `src/frameworks/Quesa` builds its core, 3DMF file format code, renderers and Mac OS platform layer as the
  32-bit PowerPC library `/System/Library/Frameworks/Quesa.framework`, which PowerPC programs that import the
  QuickDraw 3D library are bound to (`DARLING_PPC` only). The GLU tessellation sources of Mesa, the samples and
  the other platforms in the Quesa repository are not built.

## CMPH, `src/external/cmph` (submodule)

- Source: <https://github.com/bonitao/cmph>, the C Minimal Perfect Hashing Library by Davi de Castro Reis, Djamel
  Belazzougui, Fabiano Cupertino Botelho and Nivio Ziviani (its `AUTHORS`; the source files carry no copyright line);
  tag v2.0.2, commit e5f83da75bfa5cf32c65615875c327de483fe64d, with two fixes in `src/brz.c`: 64-bit pointers in packed
  BRZ on all LP64 targets, and the fraction of `c` kept in packed BRZ.
- Licence: GNU LGPL (`src/external/cmph/LGPL-2`), one of the two that its `COPYING` offers, the other being MPL 1.1.
  It bundles Bob Jenkins' 1996 hash function (`src/jenkins_hash.c`), free for any use by its own notice.
- Use: `src/libcmph` builds `/usr/lib/libcmph.dylib` from it (`src/libcmph/PROVENANCE.md`).

## FluidSynth, `src/external/fluidsynth`

- Copyright 2003-2026 Peter Hanappe and others.
- Source: <https://github.com/FluidSynth/fluidsynth> release 2.6.4, mirrored unmodified at
  <https://github.com/darlinghq/fluidsynth>.
- Licence: GNU Lesser General Public License version 2.1 or later (`src/external/fluidsynth/LICENSE`).
- Use: built by `src/CoreAudio/FluidSynth` into a separate dynamic library,
  `/usr/lib/darling/libfluidsynth.dylib`, which the DLSSynth music device of the CoreAudio component
  links; it can be replaced by another build of FluidSynth 2.
- Its submodule `gcem` (<https://github.com/kthohr/gcem>, Apache License 2.0), a header-only library,
  is compiled into it.


## SpeexDSP, `src/external/speexdsp` (submodule)

- Copyright 2002-2008 Xiph.org Foundation, Jean-Marc Valin, David Rowe, Analog Devices Inc., CSIRO and others.
- Source: <https://github.com/xiph/speexdsp>, mirrored unmodified at <https://github.com/darlinghq/darling-speexdsp>.
- Licence: three-clause BSD (`src/external/speexdsp/COPYING`).
- Use: its echo canceller, preprocessor and resampler are compiled into the CoreAudio component, whose voice processing
  unit removes echo and noise with them.


## astc-encoder, `src/external/astc-encoder` (submodule)

- Copyright 2011-2026 Arm Limited.
- Source: <https://github.com/ARM-software/astc-encoder>, release 5.7.1, unmodified.
- Licence: Apache License 2.0 (`src/external/astc-encoder/LICENSE.txt`).
- Use: the codec part of it (`Source/astcenc_*.cpp`, not the command line tool) is built into
  `/usr/lib/libate.dylib` by `src/libate`, which compresses ASTC with it and decompresses HDR ASTC.


## libjxl, highway and skcms, `src/external/libjxl`, `src/external/highway`, `src/external/skcms` (submodules)

- libjxl: Copyright (c) the JPEG XL Project Authors. <https://github.com/libjxl/libjxl> v0.13.0, commit
  5a7da83447212fe4900fc29ce97430b881caa67e, no source file modified; the submodule commit
  0a5aa24e343dc8666483394295b05549dd53ce86 only drops its nested submodules. BSD 3-clause (`LICENSE`), with an
  additional patent grant (`PATENTS`).
- highway: Copyright (c) The Highway Project Authors. <https://github.com/google/highway> commit
  457c891775a7397bdb0376bb1031e6e027af1c48 (the one libjxl v0.13.0 pins), unmodified. Dual-licensed Apache 2.0 and
  BSD 3-clause by its README; used under the BSD 3-clause terms (`LICENSE-BSD3`). Its source file headers name
  Apache 2.0 (`LICENSE`).
- skcms: Copyright (c) 2018 Google Inc. <https://github.com/google/skcms> commit
  96d9171c94b937a1b5f0293de7309ac16311b722 (the one libjxl v0.13.0 pins), unmodified. BSD 3-clause (`LICENSE`).
- brotli, `src/external/brotli`: Copyright (c) 2009, 2010, 2013-2016 by the Brotli Authors. MIT licence
  (`src/external/brotli/LICENSE`).
- The submodules come from <https://github.com/darlinghq/darling-libjxl>, <https://github.com/darlinghq/darling-highway>
  and <https://github.com/darlinghq/darling-skcms> (branch `darling-v0.13.0` in each).
- Use: `src/private-frameworks/AppleJPEGXL` builds them into
  `/System/Library/PrivateFrameworks/AppleJPEGXL.framework` (x86_64 and arm64).

## QR Code generator library, `src/frameworks/CoreImage/third_party/qrcodegen`

- Copyright (c) Project Nayuki.
- Source: <https://github.com/nayuki/QR-Code-generator>, tag v1.8.0, commit
  720f62bddb7226106071d4728c292cb1df519ceb; `c/qrcodegen.c` and `c/qrcodegen.h`, unmodified.
- Licence: MIT, in the header of both files.
- Use: compiled into CoreImage for `CIQRCodeGenerator`.

## Inter, `src/fonts/inter`

- Copyright (c) 2016 The Inter Project Authors.
- Source: <https://github.com/rsms/inter>, release 4.1,
  <https://github.com/rsms/inter/releases/download/v4.1/Inter-4.1.zip> (SHA-256
  `9883fdd4a49d4fb66bd8177ba6625ef9a64aa45899767dde3d36aa425756b11e`); `InterVariable.ttf`
  (`4989b125924991b90d05b2d16e0e388c48f7d5bb8b30539bbf9c755278d0ccaf`), `InterVariable-Italic.ttf`
  (`d6f1f6a172d9e588438db9f986fd5cfad7b30f644374080a8a9d4d91e344586f`) and `LICENSE.txt`, all unmodified.
- Licence: SIL Open Font License 1.1 (`src/fonts/inter/LICENSE.txt`, installed next to the fonts).
- Use: installed to `/usr/share/darling/fonts/Inter`, where Onyx2D opens it as the system font.

## HarfBuzz, `src/external/harfbuzz` (submodule)

- Source: <https://github.com/harfbuzz/harfbuzz>, release 15.2.0, through the <https://github.com/darlinghq/darling-harfbuzz>
  fork, whose `darling` branch adds only the build files in `darling/`.
- Licence: the "Old MIT" licence (`src/external/harfbuzz/COPYING`); individual files carry their copyright notices.
- Use: built as a static library with hidden symbols, to be linked into CoreText for text shaping.
  The tests run the shaping cases and fonts in `test/shape/data/in-house`, which are not installed.

## Moira, `src/external/moira` (submodule)

- Copyright (c) 2019 - 2026 Dirk W. Hoffmann
- Source: <https://github.com/darlinghq/darling-moira>, commit `6f8e7707b46fa531ae0b8e6783993e50bbc2d548`: the `Moira`
  directory and `LICENSE` of <https://github.com/dirkwhoffmann/Moira> commit `6fe859828f40`, unmodified, and a README.
- Licence: MIT (`src/external/moira/Moira/LICENSE`).
- `Moira/FPU/FpuEnv.cpp` follows Berkeley SoftFloat, Release 3e, by John R. Hauser, under the BSD 3-clause licence:
  "Copyright 2011, 2012, 2013, 2014, 2015, 2016, 2018 The Regents of the University of California. All rights
  reserved." The full notice is in that file and in `src/startup/mldr/emu/m68k/LICENSE-SoftFloat`.
- Use: the 68k interpreter of the classic Mac OS layer, built as a static library into `libdarling-m68k.so`. The build
  installs both licence texts under `usr/share/licenses/darling-moira`.

## SLJIT, `src/external/sljit` (submodule)

- Copyright Zoltan Herczeg.
- Source: <https://github.com/zherczeg/sljit>, commit `763ae05ee8d75f6ba15aca28273fca5ffb5a31b1`, unmodified.
- Licence: BSD 2-clause (`src/external/sljit/LICENSE`).
- Use: the code generator of the 68k JIT. `sljit_src/sljitLir.c` and the files it includes are built into
  `libdarling-m68k.so`, configured by `src/startup/mldr/emu/m68k/sljitConfigPre.h`, with hidden symbols. The build
  installs the licence text under `usr/share/licenses/darling-sljit`.

## OpenBLAS and the reference LAPACK, `src/external/openblas` (submodule)

- OpenBLAS: Copyright (c) 2011-2014, The OpenBLAS Project. It is based on GotoBLAS2, Copyright 2009, 2010 The University
  of Texas at Austin.
- LAPACK (`lapack-netlib`): Copyright (c) 1992-2023 The University of Tennessee and The University of Tennessee Research
  Foundation; (c) 2000-2023 The University of California Berkeley; (c) 2006-2023 The University of Colorado Denver.
- Source: <https://github.com/OpenMathLib/OpenBLAS>, release 0.3.34, through the
  <https://github.com/darlinghq/darling-openblas> fork, whose `darling` branch adds the build files and the thread and
  memory code in `darling/`.
- Licence: BSD 3-clause for OpenBLAS (`LICENSE`), BSD 2-clause for the code of GotoBLAS2 (in the files), modified BSD for
  LAPACK (`lapack-netlib/LICENSE`).
- Use: Accelerate's `libBLAS.dylib` and `libLAPACK.dylib` are built from it. The build installs the licence texts under
  `usr/share/licenses/darling-openblas`.

## MediaPipe Selfie Segmentation, `src/frameworks/Vision/Resources`

- Source: Google's MediaPipe Selfie Segmentation models, general and landscape, float16/1.
  The resource README records the publisher URLs, hashes and conversion changes.
- Licence: Apache 2.0 (`src/frameworks/Vision/Resources/PersonSegmentation-LICENSE.txt`).
- Use: packed weights installed as Vision framework resources for person segmentation.

## Ark Pixel Font, `src/frameworks/Carbon/IIgs/iigs_system_font.h`

- Copyright (c) 2021, TakWolf, <https://takwolf.com>.
- Source: <https://github.com/TakWolf/ark-pixel-font>, release 2026.11.10, the 10px proportional latin font in BDF form
  (`ark-pixel-font-10px-proportional-bdf-v2026.11.10.zip`, SHA-256
  `4ff006d3c3566ecc744e5e89bbe3ba7ffbafd7aed7941c54970e47e767324ca5`). Modified: only the characters of Mac OS Roman, made
  8 pixels high, in the form of a bitmap font resource. `make_system_font.py` next to it makes the file.
- Licence: SIL Open Font License 1.1 (`src/frameworks/Carbon/Classic/resources/OFL-ArkPixel.txt`), which names no reserved font
  name here.
- Not part of it: ten characters that the font lacks are Darling's own work under the same licence, from
  `src/frameworks/Carbon/Classic/resources/SystemFontSymbols.bdf`; the header of the file lists them.
- Use: the system font that Apple IIgs programs find in their memory.
