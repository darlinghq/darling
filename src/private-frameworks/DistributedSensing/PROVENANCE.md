# DistributedSensing.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, the exported `DSErrorDomain` string constant, and `<darling-stub-forwarding.h>` forwarding only, not DistributedSensing functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `DistributedSensing` | Rung 4 | Loaded by its path in the Darling guest probe |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`) | Own code | What this stub's source uses |
| Exact 27 exported symbol names (1 constant, 13 classes, 13 metaclasses, 0 ivars) | Rung 5 | Exported symbol names only |
| Value of `DSErrorDomain` (`@"DSErrorDomain"`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Direct superclasses of all 13 classes (incl. intra-framework `DSMotionStateListenerProxy : DSListener`, `DSMotionProvider : DSProvider`, `DSListenerDevice` / `DSProviderDevice : DSRapportDevice`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`16` to `200` bytes across the 13 classes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of all 13 classes remain unknown.
