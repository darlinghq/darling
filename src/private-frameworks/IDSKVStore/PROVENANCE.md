# IDSKVStore.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 800.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not key-value storage or error semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name `IDSKVStore`, `LC_ID_DYLIB` `compatibility_version 1.0.0`, `current_version 800.0.0` | Rung 5 | Reference Mach-O metadata |
| Bundle version `A` | GUESS | Standard framework layout convention (unrecorded in reference metadata) |
| Linked `LC_LOAD_DYLIB` deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`) | Rung 5 | Reference Mach-O load command list (minimized subset for stub scope) |
| Omitted `CoreFoundation`, `CoreSDB`, `IDSFoundation`, `IMFoundation`, `Marco`, and `Security` direct load deps | Rung 5 / GUESS | Presence in reference metadata (Rung 5); omission rationale for minimal stub (`GUESS`) |
| Exact 4 exported symbol names (2 Objective-C classes, 2 metaclasses, 0 ivars) | Rung 5 | Reference Mach-O export metadata (names only) |
| Direct superclass `NSObject` for `IDSKVDeleteContext` and `IDSKVStore` | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` (`IDSKVDeleteContext`: `24`, `IDSKVStore`: `64`) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, methods, storage logic, or error semantics beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of `IDSKVDeleteContext` and `IDSKVStore` remain unknown.
