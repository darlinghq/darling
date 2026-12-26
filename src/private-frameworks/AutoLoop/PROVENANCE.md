# AutoLoop.framework

Minimal clean-room stub for `AutoLoop.framework` exporting 73 flat C symbols
with `LC_ID_DYLIB` `compatibility_version` `1.0.0` and `current_version`
`1.0.0`, linked strictly against `libSystem.B.dylib` and
`CoreFoundation.framework`.

## Clean-Room Basis

- Evidence comes solely from static Mach-O metadata (library versions, load
  dependencies, static import counts, client bindings, and exported symbol
  names) and a Darling guest black-box runtime probe of the 21 string
  constants read via `UTF8String`.
- No disassembly, decompilation, class dumps, restricted source, or internal
  addresses or offsets were read or used.

## Evidence Rungs by Category

| Category | Count | Ladder Rung and Source |
| --- | --- | --- |
| Framework identity and versions (`1.0.0`/`1.0.0`) | 1 | Static Mach-O metadata |
| String constants (`CFSTR(...)`) | 21 | Static metadata (export names, client bindings) plus Darling guest black-box runtime probe (verbatim values) |
| Unprobed pure-C stub functions (`return 0`) | 52 | Static metadata by elimination; marked `GUESS` |
| ObjC classes, metaclasses, ivars, ehtypes, Swift, C++, re-exports | 0 | Static metadata |

## Explicit `GUESS` Items

1. **String constant C qualifier:** The Darling guest probe confirms each of
   the 21 constants is an `NSString *` or toll-free-bridged `CFStringRef`
   readable via `UTF8String`. Whether upstream headers declare
   `NSString * const`, `CFStringRef const`, or a mutable pointer is `GUESS`.
2. **Unprobed 52 exports:** Static flat export metadata does not prove whether
   each symbol is executable code or global data, nor its parameter list,
   return type, or return semantics. All 52 are implemented as
   `intptr_t <name>(void) { return 0; }` (`GUESS`).
3. **`libsystem_trace.dylib` umbrella relationship:** `libsystem_trace.dylib`
   appears in static imports (4 symbols) but not direct load dependencies,
   which is consistent with umbrella re-exporting through `libSystem.B.dylib`
   (`GUESS`). This stub emits zero logging or signpost calls and imports no
   symbols from it.

## Risks of `return 0` Stubs

Because the 52 unprobed exports return `0` without performing work:

- Callers interpreting the return value as an `int` or `OSStatus` status code
  receive `0`, which is commonly treated as success even though no operation
  occurred.
- Callers expecting a pointer (for example `CFDictionaryRef`, `CFURLRef`,
  `CFStringRef`, or an opaque handle) receive `NULL`, risking a null
  dereference or unexpected error handling.
- Callers expecting a boolean receive `false`.
- Callers expecting floating-point or aggregate return values, or accessing an
  export as global data, face an ABI or type mismatch if executed at runtime.

No stub logs to `stdout`, `stderr`, `os_log`, or signposts.

## Omitted Upstream Dependencies and Static Imports

This stub links strictly against `libSystem.B.dylib` and
`CoreFoundation.framework`, with zero weak, re-export, upward, or lazy load
commands.

- **Omitted direct load dependencies (14):** `AVFoundation`, `Accelerate`,
  `CMCapture`, `CoreGraphics`, `CoreImage`, `CoreMedia`, `CoreServices`,
  `CoreVideo`, `Foundation`, `ImageIO`, `InertiaCam`, `VideoToolbox`,
  `libc++.1.dylib`, `libobjc.A.dylib`.
- **Omitted static imports (33):** `CMCapture` (4), `InertiaCam` (25),
  `libsystem_trace.dylib` (4).

## Missing Metadata Fields

- **Target architectures:** Absent from the input metadata. The build uses
  Darling's `FAT`-compatible `add_framework` pattern without
  single-architecture conditionals.
- **Per-symbol re-export membership:** Static metadata lists 0 annotated
  re-exports, but flat export names alone do not prove none of the 73 symbols
  are re-exported internally. All 73 are defined locally with 0 re-export load
  commands.
- **Callers beyond `PhotoImaging`:** Recorded static client bindings list 22
  symbols referenced by `PhotoImaging` (11 constants and 11 stubs). Dynamic
  callers or binaries outside that scan set are unknown.
