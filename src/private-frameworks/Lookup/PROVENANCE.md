# Lookup.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 10 `NSString` constants, 3 presence-only placeholders, and `<darling-stub-forwarding.h>` forwarding only, not Lookup functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `Lookup`, `LC_ID_DYLIB` `compatibility_version 1.0.0`, `current_version 1.0.0`, `0` re-exports | Rung 5 | Reference Mach-O metadata |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Minimal `LC_LOAD_DYLIB` deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`, `AppKit.framework`) | Rung 5 / GUESS | Subset of reference load commands (10 others omitted for stub scope) |
| Exact 21 exported symbol names (10 `NSString` constants, 3 presence-only globals, 4 classes, 4 metaclasses, 0 ivars) | Rung 5 | Reference Mach-O export metadata (names only) |
| Values of 10 `NSString` constants (`LUNotificationPopoverWillClose`, `LUTermOption*`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Kinds, signatures, constness, and placeholder values of 3 presence-only globals (`LUCanConnectToService`, `LULookupVersionNumber`, `LULookupVersionString`) | GUESS | Presence observed in Darling guest black-box probe (not dereferenced) |
| Direct superclasses of 4 classes (`LULookupRemoteViewController : NSViewController`; 3 `: NSObject`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8`, `240`, `48`, `16` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of all 4 classes remain unknown.
