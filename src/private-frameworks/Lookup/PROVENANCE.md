# Lookup.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 10 `NSString` constants, 3 presence-only placeholders, and `<darling-stub-forwarding.h>` forwarding only, not Lookup functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `Lookup` | Rung 4 | Loaded by its path in the Darling guest probe |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`), `AppKit` (superclass `NSViewController`) | Own code | What this stub's source uses, with the superclasses from the guest probe |
| Exact 21 exported symbol names (10 `NSString` constants, 3 presence-only globals, 4 classes, 4 metaclasses, 0 ivars) | Rung 5 | Exported symbol names only |
| Values of 10 `NSString` constants (`LUNotificationPopoverWillClose`, `LUTermOption*`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Kinds, signatures, constness, and placeholder values of 3 presence-only globals (`LUCanConnectToService`, `LULookupVersionNumber`, `LULookupVersionString`) | GUESS | Presence observed in Darling guest black-box probe (not dereferenced) |
| Direct superclasses of 4 classes (`LULookupRemoteViewController : NSViewController`; 3 `: NSObject`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8`, `240`, `48`, `16` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of all 4 classes remain unknown.
