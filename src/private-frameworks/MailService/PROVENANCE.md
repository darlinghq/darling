# MailService.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 2 `NSString` constants, and minimal catch-all forwarding for 3 `NSObject` classes only, not MailService functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `MailService` | Rung 5 | The SDK's `MailService.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `MailService.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 8 exported symbol names (3 classes, 3 metaclasses, 2 `NSString` constants, 0 ivars) | Rung 5 | The names in the SDK's `MailService.tbd` |
| Values of 2 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Direct superclass `NSObject` of all 3 classes | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`16` to `120` bytes across the 3 classes; 3 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
The guest probe saw `MSEmailModel` conform to `NSCoding` and `NSSecureCoding`; in this stub it does not.
Internal layout, properties, protocols, methods of all 3 classes remain unknown.
The stub has the names that the Mail app imports, not the rest of the `.tbd`.
