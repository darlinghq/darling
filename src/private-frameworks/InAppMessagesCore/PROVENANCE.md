# InAppMessagesCore.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 3 `NSString` constants, 4 presence-only placeholder globals, and `<darling-stub-forwarding.h>` forwarding only, not InAppMessagesCore functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `InAppMessagesCore`, `LC_ID_DYLIB` `compatibility_version 1.0.0`, `current_version 1.0.0`, `0` re-exports | Rung 5 | Reference Mach-O metadata |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Minimal `LC_LOAD_DYLIB` deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`) | Rung 5 / GUESS | Subset of reference load commands (`iTunesCloud`, `CoreFoundation` omitted for stub scope) |
| Exact 31 exported symbol names (3 `NSString` constants, 4 presence-only globals, 12 classes, 12 metaclasses, 0 ivars) | Rung 5 | Reference Mach-O export metadata (names only) |
| Values of 3 `NSString` constants (`IAMApplicationDidBecomeActiveEventName`, `IAMWebProcessShouldDismissPresentationBeforeOpen`, `IAMWebProcessShouldDismissPresentationBeforePerformingAction`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Types, constness, and placeholder values of 4 presence-only globals (`IAMLogCategoryDefault`, `IAMLogCategoryDefault_Oversize`, `InAppMessagesCoreVersionNumber`, `InAppMessagesCoreVersionString`) | GUESS | Presence observed in Darling guest black-box probe (not dereferenced) |
| Direct superclasses of all 12 classes (incl. intra-framework `IAMCountableEvent : IAMEvent`, `IAMApplicationDidBecomeActiveEvent : IAMCountableEvent`, `IAMValueEvent : IAMEvent`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`16` to `64` bytes across the 12 classes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of all 12 classes remain unknown.
