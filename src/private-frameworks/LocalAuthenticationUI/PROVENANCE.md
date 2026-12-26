# LocalAuthenticationUI.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 2 `NSString` constants, 1 `NIL` placeholder, 7 `TAGGED_OR_NON_OBJC` placeholders, 5 presence-only placeholders, and `<darling-stub-forwarding.h>` forwarding only, not authentication UI behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `LocalAuthenticationUI` | Rung 4 | Loaded by its path in the Darling guest probe |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` and private-framework install-name prefix | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`), `AppKit` (superclasses `NSViewController` and `NSView`), `QuartzCore` (superclass `CALayer`), `ViewBridge` (superclass `NSRemoteViewController`) | Own code | What this stub's source uses, with the superclasses from the guest probe |
| Exact 27 exported symbol names (15 globals/functions, 6 classes, 6 metaclasses, 0 ivars) | Rung 5 | Exported symbol names only |
| Values of 2 `NSString` constants (`LAUIAuthenticationSheetAccountBlocked`, `LAUIAuthenticationSheetBackoffTimeout`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Types and placeholder `NULL` values of `LAAuthenticatorNone` (`NIL`), 7 `TAGGED_OR_NON_OBJC` globals, and `LAUIUserPasswordViewControllerHorizontalHuggingPriority` | GUESS | Probe observed `NIL` / `TAGGED_OR_NON_OBJC` / presence-only (not dereferenced) |
| Kinds, signatures, and `NULL` return of 4 `_LAUIAuthentication*` stub functions | GUESS | Presence observed in Darling guest black-box probe (not dereferenced) |
| Direct superclasses of 6 classes (`NSViewController`, `NSView`, `CALayer`, `NSObject`, `NSRemoteViewController`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`48` to `1072` bytes across the 6 classes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of all 6 classes remain unknown.
