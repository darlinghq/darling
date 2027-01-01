# SiriKitInvocation.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 126 `NSString` constants, 4 other symbols, and minimal catch-all forwarding for 17 `NSObject` classes only, not SiriKitInvocation functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `SiriKitInvocation` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 164 exported symbol names (17 classes, 17 metaclasses, 126 `NSString` constants, 4 other symbols, 0 ivars) | Rung 5 | Exported symbol names only |
| Values of 126 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| 1 function without known signature (`SKIDefaultLog`), returning `NULL` | Rung 4 for the page kind, GUESS for being functions, signatures and results | Darling guest black-box runtime probe: executable page |
| 1 placeholder data symbol (`SKILogSubsystem`) | Rung 4 for the page kind, GUESS for type and value | Darling guest black-box runtime probe: data page (not dereferenced) |
| Version symbols (`SiriKitInvocationVersionNumber`, `SiriKitInvocationVersionString`) | GUESS | Placeholders matching this stub's version 1.0.0 |
| Direct superclass `NSObject` of all 17 classes | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `72` bytes across the 17 classes; 4 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, methods of all 17 classes, and the meaning of the 4 other symbols remain unknown.
