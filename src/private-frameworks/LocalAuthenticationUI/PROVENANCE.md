# LocalAuthenticationUI.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 2005.160.7`). Provides link/load compatibility, 2 `NSString` constants, 1 `NIL` placeholder, 7 `TAGGED_OR_NON_OBJC` placeholders, 5 presence-only placeholders, and `<darling-stub-forwarding.h>` forwarding only, not authentication UI behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `LocalAuthenticationUI`, `LC_ID_DYLIB` `compatibility_version 1.0.0`, `current_version 2005.160.7`, `0` re-exports | Rung 5 | Reference Mach-O metadata |
| Bundle version `A` and private-framework install-name prefix | GUESS | Standard framework layout convention |
| Minimal `LC_LOAD_DYLIB` deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation`, `AppKit`, `QuartzCore`, `ViewBridge`) | Rung 5 / GUESS | Subset of reference load commands (10 others omitted for stub scope) |
| Exact 27 exported symbol names (15 globals/functions, 6 classes, 6 metaclasses, 0 ivars) | Rung 5 | Reference Mach-O export metadata (names only) |
| Values of 2 `NSString` constants (`LAUIAuthenticationSheetAccountBlocked`, `LAUIAuthenticationSheetBackoffTimeout`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Types and placeholder `NULL` values of `LAAuthenticatorNone` (`NIL`), 7 `TAGGED_OR_NON_OBJC` globals, and `LAUIUserPasswordViewControllerHorizontalHuggingPriority` | GUESS | Probe observed `NIL` / `TAGGED_OR_NON_OBJC` / presence-only (not dereferenced) |
| Kinds, signatures, and `NULL` return of 4 `_LAUIAuthentication*` stub functions | GUESS | Presence observed in Darling guest black-box probe (not dereferenced) |
| Direct superclasses of 6 classes (`NSViewController`, `NSView`, `CALayer`, `NSObject`, `NSRemoteViewController`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`48` to `1072` bytes across the 6 classes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of all 6 classes remain unknown.
