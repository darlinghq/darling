# DistributedSensing.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, the exported `DSErrorDomain` string constant, and `<darling-stub-forwarding.h>` forwarding only, not DistributedSensing functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `DistributedSensing`, `LC_ID_DYLIB` `compatibility_version 1.0.0`, `current_version 1.0.0`, `0` re-exports | Rung 5 | Reference Mach-O metadata |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Minimal `LC_LOAD_DYLIB` deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`) | Rung 5 / GUESS | Subset of reference load commands (`CoreAnalytics`, `CoreUtils`, `Rapport`, `CoreFoundation` omitted for stub scope) |
| Exact 27 exported symbol names (1 constant, 13 classes, 13 metaclasses, 0 ivars) | Rung 5 | Reference Mach-O export metadata (names only) |
| Value of `DSErrorDomain` (`@"DSErrorDomain"`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Direct superclasses of all 13 classes (incl. intra-framework `DSMotionStateListenerProxy : DSListener`, `DSMotionProvider : DSProvider`, `DSListenerDevice` / `DSProviderDevice : DSRapportDevice`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`16` to `200` bytes across the 13 classes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of all 13 classes remain unknown.
