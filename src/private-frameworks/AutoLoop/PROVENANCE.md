# AutoLoop.framework

Minimal clean-room stub for `AutoLoop.framework` exporting 73 flat C symbols
with `compatibility_version` `1.0.0` and `current_version` `1.0.0` (Darling's
default; not a claim about Apple's version), linked strictly against `libSystem.B.dylib` and
`CoreFoundation.framework`.

## Clean-Room Basis

- Evidence comes solely from the exported symbol names and a Darling guest black-box runtime probe of the 21 string
  constants read via `UTF8String`.
- No disassembly, decompilation, class dumps, restricted source, or internal
  addresses or offsets were read or used.

## Evidence Rungs by Category

| Category | Count | Ladder Rung and Source |
| --- | --- | --- |
| Framework name | 1 | The image whose exported symbol names are used |
| String constants (`CFSTR(...)`) | 21 | Exported symbol names plus Darling guest black-box runtime probe (verbatim values) |
| Unprobed pure-C stub functions (`return 0`) | 52 | Exported symbol names, by elimination; marked `GUESS` |
| ObjC classes, metaclasses, ivars, ehtypes, Swift, C++ | 0 | Exported symbol names |

## Explicit `GUESS` Items

1. **String constant C qualifier:** The Darling guest probe confirms each of
   the 21 constants is an `NSString *` or toll-free-bridged `CFStringRef`
   readable via `UTF8String`. Whether upstream headers declare
   `NSString * const`, `CFStringRef const`, or a mutable pointer is `GUESS`.
2. **Unprobed 52 exports:** The export names do not prove whether
   each symbol is executable code or global data, nor its parameter list,
   return type, or return semantics. All 52 are implemented as
   `intptr_t <name>(void) { return 0; }` (`GUESS`).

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

## Linked Libraries

This stub's source uses `libSystem.B.dylib` (C library) and
`CoreFoundation.framework` (the class of constant strings), and links only
those two.

## Unknowns

- **Target architectures:** Not known from the export names. The build uses
  Darling's `FAT`-compatible `add_framework` pattern without
  single-architecture conditionals.
- **Per-symbol re-export membership:** The export names alone do not prove none of the 73 symbols
  are re-exported internally. All 73 are defined locally with 0 re-export load
  commands.
- **Callers:** Unknown.
