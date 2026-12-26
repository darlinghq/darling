# EmailAddressing.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 3864.255.51`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not email address parsing, generation, or set behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `EmailAddressing`, `LC_ID_DYLIB` `compatibility_version 1.0.0`, `current_version 3864.255.51` | Rung 5 | Reference Mach-O metadata |
| Bundle version `A` | GUESS | Standard framework layout convention (unrecorded in reference metadata) |
| Linked `LC_LOAD_DYLIB` deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`) | Rung 5 | Reference Mach-O load command list (minimized subset for stub scope) |
| Omitted `CoreFoundation`, `EmailFoundation`, and `libicucore.A.dylib` direct load deps | Rung 5 / GUESS | Presence in reference metadata (Rung 5); omission rationale for minimal stub (`GUESS`) |
| Exact 13 exported symbol names (6 Objective-C classes, 6 metaclasses, 1 global `EAAddressComment`, 0 ivars) | Rung 5 | Reference Mach-O export metadata (names only) |
| Kind, signature, and behavior of `EAAddressComment` (stub returning `NULL`) | GUESS | Presence observed in Darling guest black-box probe (not dereferenced or called) |
| Direct superclasses (`NSObject` for `EAEmailAddressGenerator`, `EAEmailAddressLists`, `EAEmailAddressParser`, `_EAEmailAddress`; `NSMutableSet` for `EAEmailAddressSet`; `NSEnumerator` for `_EAEmailAddressSetEnumerator`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` (`EAEmailAddressGenerator`: `8`, `EAEmailAddressLists`: `8`, `EAEmailAddressParser`: `8`, `EAEmailAddressSet`: `16`, `_EAEmailAddress`: `16`, `_EAEmailAddressSetEnumerator`: `80`) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of all 6 classes remain unknown.
