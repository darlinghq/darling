# FaceTimeNameUtility.framework Clean-Room Provenance

This private framework is a minimal clean-room Objective-C forwarding stub for `_OBJC_CLASS_$_FTNUServiceNames`.

## Ladder Rungs Used

- **Rung 1 (Apple OSS):** Searched vendored external trees; zero definitions found.
- **Rung 2 (Vendored headers):** Searched SDK headers and `src/private-frameworks/`; zero definitions found.
- **Rung 3 (Repo conventions):** Modeled on merged `CPMS` (Objective-C forwarding stub layout and `tests/src/cpms.m`), `CoreSpotlight` / `ICADevices` (`double` and `const unsigned char[]` version exports), and `darling-stub-forwarding.h`.
- **Rung 5 (Exported symbol names only):** The exact 4 names (`_FaceTimeNameUtilityVersionNumber`, `_FaceTimeNameUtilityVersionString`, `_OBJC_CLASS_$_FTNUServiceNames`, `_OBJC_METACLASS_$_FTNUServiceNames`).
- **Own code:** Linked libraries, from what this stub's source uses: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSInvocation`) and `CoreFoundation` (the class of constant strings).
- **Rung 6 (Conservative placeholders):** Marked `GUESS` below.

## GUESS Items

| Item | Value | Basis |
| --- | --- | --- |
| `compatibility_version`, `current_version` | `1.0.0`, `1.0.0` | Darling's default; not a claim about Apple's version |
| `FaceTimeNameUtilityVersionNumber` | `double` = `1.0` | Follows the stub's current version `1.0.0` |
| `FaceTimeNameUtilityVersionString` | `const unsigned char[]` = `"@(#)PROGRAM:FaceTimeNameUtility\n"` | Matches `CoreSpotlight` array format |
| `FTNUServiceNames` superclass | `NSObject` | Matches `CPMS` forwarding stub convention |
| `FTNUServiceNames` ivars / instance size | Zero ivars, no `_reserved` padding | No runtime size probes exist yet |

## Forwarding Stub Caveats

Via `darling-stub-forwarding.h`:
- Every forwarded call logs `"Stub called: %@ in %@"` via `NSLog`.
- Synthesized signatures assume object-typed arguments (capped at `DARLING_STUB_MAX_ARGUMENTS`, 60) and write a zero/`NULL` return value.
- Safe only for `void`, object, pointer, and integer-sized scalar returns.
- Unsafe for floating-point returns, struct returns, or out-parameters.

## Open Probe Gaps

- Static analysis cannot observe `objc_msgSend` or `dlsym` callers of `FTNUServiceNames`; actual selector names, return types, and required non-nil semantics remain unknown until observed via Rung 4 runtime evidence.
- Exact superclass, ivars, instance size, and version symbol values remain unprobed placeholders.
