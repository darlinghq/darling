# Userland Build-Gap Probe (`libdispatch`, `objc4`, `CoreFoundation`)

SPDX-License-Identifier: GPL-3.0-only

Probe-only measurement of what stands between our private arm64 `libSystem.B.dylib`,
`libc++abi.dylib`, and `libc++.1.dylib` (1100 unique exported symbols) and building
Darling's pinned `libdispatch`, `objc4`, and `CoreFoundation` at `-O2` with
`-nostdinc -nostdinc++` and zero `.sdk/` headers.

No upstream source is vendored, and no APSL-2.0 binary is linked into a GPL-3.0
process. `fetch.sh` clones the 3 pinned repos into `build-macos/userland-probe/ext`
(blobless, exact SHA check).

## Pinned Inputs and Licence Gate

| Library | Repo | SHA | Licence | Gate |
|---|---|---|---|---|
| `libdispatch` | `darlinghq/darling-libdispatch` | `820e37e0e7937d8649e384bf5804f34365ae3646` | Apache-2.0 (`LICENSE`) | Unblocked legally (GPL-3.0 compatible); headers/deps decide buildability |
| `objc4` | `darlinghq/darling-objc4` | `11996c1189794c94a49f8ecb96adcc18ade75ee3` | APSL-2.0 (`APPLE_LICENSE`) | Owner/legal gate: linking an APSL-2.0 dylib into a GPL-3.0 process is unresolved |
| `corefoundation` | `darlinghq/darling-corefoundation` | `835e4019d27273fb5787a937e56365ee606fdd25` | Mixed: APSL-2.0 (`APPLE_LICENSE`), MPL-2.0 (`LICENSE`), Apache-2.0 with Runtime Library Exception (`THIRD-PARTY-NOTICES.md`), and 11 `GPL-3.0-or-later` files | Owner/legal gate: 75 APSL-2.0 files plus 11 `GPL-3.0-or-later` files inside the same repo (parallel to `darling-dyld`); `probe.py` reports `APSL-2.0` because it checks `APPLE_LICENSE` first |

Per-file header breakdown of the 139 probed `corefoundation` sources: 75 APSL-2.0,
11 `GPL-3.0-or-later` (`CFFileDescriptor.c`, `CFDistributedNotification.c`,
`CFXPCBridge.c`, `CFPasteboard.c`, `CFPasteboardMach.c`, `CFPasteboardService.c`,
`CFPasteboardStore.c`, `CFAppVersionCheck.c`, `NSForwarding.m`,
`CFStringLocalizedFormat.m`, `FoundationExceptions.m`), 1 explicit MPL-2.0
(`CFBundle_ResourceMap.c`), 44 Apportable headers without licence text (defaulting to
MPL-2.0 per `LICENSE`), and 8 headerless files (defaulting to MPL-2.0 per `LICENSE`).

## Results (`run.sh`, Release `-O2`, zero `.sdk/` leaks)

### With 57 clean-room Darwin/POSIX/BSD/Mach headers (current)

| Library | Sources | Skipped (`${...}`) | Compile OK | Fail | Dangling Symlinks | First Fatal Header(s) | Static Missing Includes | Undefined Symbols (compiled `.o`) |
|---|---:|---|---:|---:|---:|---|---:|---|
| `libdispatch` | 31 | 2 (`protocolServer.c`, `protocolUser.c`) | 2 (0 symbols) | 29 | 0 (0 include) | `pthread/workqueue_private.h` (27), `objc/NSObject.h` (2) | 75 (`3 posix_c`, `24 darwin_private`, `17 cross_lib`, `31 other`) | none |
| `objc4` | 38 | 0 | 6 (1 non-empty) | 32 | 0 (0 include) | `objc/objc-api.h` (28), `mach/vm_param.h` (2), `arm/arch.h` (1), `os/feature_private.h` (1) | 46 (`0 posix_c`, `23 darwin_private`, `15 cross_lib`, `8 other`) | `_objc_release`, `_objc_retain` (intra-`objc4`) |
| `corefoundation` | 139 | `${cf_c_sources}` (expanded above), `${cf_urlcomponents_sources}` | 0 | 139 | 78 (40 include, 38 root) | `CoreFoundation/CFBase.h` (139) | 167 (`11 posix_c`, `23 darwin_private`, `114 cross_lib`, `19 other`) | none |

### Baseline (prior to the 57 clean-room headers)

| Library | Sources | Skipped (`${...}`) | Compile OK | Fail | Dangling Symlinks | First Fatal Header(s) | Static Missing Includes | Undefined Symbols (compiled `.o`) |
|---|---:|---|---:|---:|---:|---|---:|---|
| `libdispatch` | 31 | 2 (`protocolServer.c`, `protocolUser.c`) | 2 (0 symbols) | 29 | 0 (0 include) | `Availability.h` (29) | 130 (`16 posix_c`, `64 darwin_private`, `17 cross_lib`, `33 other`) | none |
| `objc4` | 38 | 0 | 6 (1 non-empty) | 32 | 0 (0 include) | `TargetConditionals.h` (28), `arm/arch.h` (1), `libkern/OSAtomic.h` (1), `mach/vm_param.h` (1), `os/feature_private.h` (1) | 61 (`5 posix_c`, `33 darwin_private`, `15 cross_lib`, `8 other`) | `_objc_release`, `_objc_retain` (intra-`objc4`) |
| `corefoundation` | 139 | `${cf_c_sources}` (expanded above), `${cf_urlcomponents_sources}` | 0 | 139 | 78 (40 include, 38 root) | `CoreFoundation/CFBase.h` (139) | 190 (`20 posix_c`, `37 darwin_private`, `114 cross_lib`, `19 other`) | none |

### Key Takeaways

1. **57 clean-room minimal headers cleared all baseline first-fatal stops for `libdispatch` and `objc4`, and all `objc4` POSIX headers.**
   `libdispatch` dropped from 130 to 75 static missing includes (`posix_c` `16 -> 3`, `darwin_private` `64 -> 24`),
   and all 27 C/C++ sources now advance from `Availability.h` past `sys/types.h`, the added `mach/*` headers, `malloc/malloc.h`,
   and `libkern/*` to `pthread/workqueue_private.h` (while the 2 `.m` files stop on `objc/NSObject.h`).
   `objc4` dropped from 61 to 46 (`posix_c` `5 -> 0`) and cleared all 28 `TargetConditionals.h` stops (now
   `objc/objc-api.h`). `corefoundation` dropped from 190 to 167 (`posix_c` `20 -> 11`, `darwin_private` `37 -> 23`).
2. **Compiled-object counts include empty translation units.** Both `libdispatch`
   objects (`resolver/resolver.c`, `src/introspection.c`) define 0 symbols. Five of
   six `objc4` objects (`*-old.mm`) are wrapped in `#if !__OBJC2__` and define 0
   symbols; only `Messengers.subproj/objc-retain-release-helpers-arm64.S` defines
   symbols (52 trampolines), and its two undefined symbols (`_objc_release`,
   `_objc_retain`) are intra-`objc4` references to uncompiled `runtime/NSObject.mm`,
   not missing `libSystem`/`libc++` exports.
3. **`libdispatch` is the only legally unblocked candidate of the three** (Apache-2.0).
   With the 2026-12-24 clean-room headers decision and the 57 added headers in place, what remains
   for `libdispatch` is the rest of the private header surface (led by `pthread/workqueue_private.h`,
   `os/atomic_private.h`, `pthread/private.h`, and `mach/mach_{eventlink,sync_ipc,voucher}.h`),
   `objc/NSObject.h` for the 2 `.m` sources, and MIG-generated outputs (`src/protocol.defs`,
   `src/firehose/firehose.defs`, `src/firehose/firehose_reply.defs`: `protocol.h`, `protocolServer.h`,
   `protocolServer.c`, `protocolUser.c`).
4. **`corefoundation` has 78 dangling symlinks:** 40 under `include/CoreFoundation/`
   point directly at the uninitialized nested `submodules/swift-corelibs-foundation`
   submodule, and 38 at repo root point to `include/CoreFoundation/*.h` (indirectly
   dangling). All 139 sources stop on `CoreFoundation/CFBase.h`, and
   `${cf_urlcomponents_sources}` (incl. `cfurlcomponents-shim/CFURLComponentsRegistration.c`)
   is unprobed because it depends on that submodule.
5. **`objc4` and `corefoundation` remain owner/legal-gated** on the APSL-2.0 linking
   question (same open decision as dyld, plus the mixed APSL-2.0/GPL-3.0-or-later
   boundary inside `corefoundation`).

## Reproducing

```sh
tests/mldr/macos/probes/userland/run.sh
# Offline re-run reusing existing fetched sources and C++ runtime build:
SKIP_FETCH=1 CXX_OUT=build-macos/cxx/out CXX_EXT=build-macos/dyld/ext \
    tests/mldr/macos/probes/userland/run.sh
```

`probe.py --self-test` verifies that the missing-header, relative `.sdk/`, `.SDK/`,
and escaped-space `sdk_path` detectors all catch synthetic probes.
