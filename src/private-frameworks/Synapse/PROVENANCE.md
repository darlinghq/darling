# Synapse.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 39 `NSString` constants, 8 placeholder functions, and minimal catch-all forwarding for 36 `NSObject` classes only, not Synapse functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `Synapse` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 119 exported symbol names (36 classes, 36 metaclasses, 39 `NSString` constants, 8 functions, 0 ivars) | Rung 5 | Exported symbol names only |
| Values of 39 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Eight functions without known signatures (`SYEquivalentUserActivities`, `SYIsLinkableUserActivity`, `SYIsPhone`, `SYIsQuickNoteAvailable`, `SYIsQuickNoteOnPhoneEnabled`, `SYIsReturnToSenderAllowed`, `SYIsReturnToSenderEnabled`, `SYMakeEditNoteUserActivity`); each returns `NULL` | Rung 4 for the page kind, GUESS for being functions, signatures and results | Darling guest black-box runtime probe: each address is on an executable page |
| Direct superclass `NSObject` of all 36 classes | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `104` bytes across the 36 classes; 28 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, methods of all 36 classes, and signatures and results of the 8 functions remain unknown.
