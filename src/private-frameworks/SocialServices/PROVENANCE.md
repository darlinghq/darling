# SocialServices.framework Clean-Room Provenance

This private framework is a minimal clean-room Objective-C forwarding stub added because a cache client statically binds `_OBJC_CLASS_$_SLGoogleAuthController`.

## Ladder Rungs Used

- **Rung 1 (Apple OSS):** Searched vendored external trees; zero definitions found.
- **Rung 2 (Vendored headers):** Searched SDK headers and `src/private-frameworks/`; zero definitions found.
- **Rung 3 (Repo conventions):** Modeled on merged `CoreKDL` and `FaceTimeNameUtility` (Objective-C forwarding stub layout, `PROVENANCE.md`, and `tests/src/facetimenameutility.m`) and `darling-stub-forwarding.h`.
- **Rung 5 (Demand analysis):** Install name `/System/Library/PrivateFrameworks/SocialServices.framework/Versions/A/SocialServices`, compatibility version `0.0.0`, current version `0.0.0`, and exact 2 exported symbol names (`_OBJC_CLASS_$_SLGoogleAuthController`, `_OBJC_METACLASS_$_SLGoogleAuthController`). No version-number or version-string symbols are exported, so none are added.
- **Rung 6 (Conservative placeholders):** Marked `GUESS` below.

## GUESS Items

| Item | Value | Basis |
| --- | --- | --- |
| `SLGoogleAuthController` superclass | `NSObject` | Matches `CoreKDL` / `FaceTimeNameUtility` forwarding stub convention |
| `SLGoogleAuthController` ivars / instance size | Zero ivars, no `_reserved` padding | No runtime size probes exist yet |

## Forwarding Stub Caveats

Via `darling-stub-forwarding.h`:
- Every forwarded call logs `"Stub called: %@ in %@"` via `NSLog`.
- Synthesized signatures assume object-typed arguments (capped at `DARLING_STUB_MAX_ARGUMENTS`, 60) and write a zero/`NULL` return value.
- Safe only for `void`, object, pointer, and integer-sized scalar returns.
- Unsafe for floating-point returns, struct returns, or out-parameters.

## Open Probe Gaps

- Static analysis cannot observe `objc_msgSend` or `dlsym` callers of `SLGoogleAuthController`; actual selector names, return types, and required non-nil semantics remain unknown until observed via Rung 4 runtime evidence.
- Exact upstream superclass, ivars, and instance size remain unprobed placeholders.
