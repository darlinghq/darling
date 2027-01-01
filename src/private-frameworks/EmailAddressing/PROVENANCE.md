# EmailAddressing.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, `<darling-stub-forwarding.h>` forwarding, and three `EAEmailAddressParser` parsing helpers (`rawAddressFromFullAddress:`, `addressDomainFromAddress:`, and our own `angleRangeInFullAddress:`, which `EmailCore` uses for the display name, and `singleAddressPartOfFullAddress:`, with which `EmailCore` refuses text that could hold more than one address: GUESS for that rule), not full email address generation or set behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `EmailAddressing` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSMutableSet`, `NSEnumerator`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 13 exported symbol names (6 Objective-C classes, 6 metaclasses, 1 global `EAAddressComment`, 0 ivars) | Rung 5 | Exported symbol names only |
| Kind, signature, and behavior of `EAAddressComment` (stub returning `NULL`) | GUESS | Presence observed in Darling guest black-box probe (not dereferenced or called) |
| Direct superclasses (`NSObject` for `EAEmailAddressGenerator`, `EAEmailAddressLists`, `EAEmailAddressParser`, `_EAEmailAddress`; `NSMutableSet` for `EAEmailAddressSet`; `NSEnumerator` for `_EAEmailAddressSetEnumerator`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` (`EAEmailAddressGenerator`: `8`, `EAEmailAddressLists`: `8`, `EAEmailAddressParser`: `8`, `EAEmailAddressSet`: `16`, `_EAEmailAddress`: `16`, `_EAEmailAddressSetEnumerator`: `80`) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |
| `+[EAEmailAddressParser rawAddressFromFullAddress:]` and `+[EAEmailAddressParser addressDomainFromAddress:]` | Rung 4 for the selectors, GUESS for parsing behavior | Mail called both in a Darling guest while opening a compose window; RFC 5322 angle-addr, comment-stripping, and domain extraction are our own implementation |

Zero ivars, properties, protocols, or methods beyond forwarding and the three parser methods above are fabricated.
Internal layout, properties, protocols, and remaining methods of all 6 classes remain unknown.
