# BridgeXPC.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not BridgeXPC connection or listener IPC behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `BridgeXPC` | Rung 4 | Loaded by its path in the Darling guest probe |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSInvocation`) | Own code | What this stub's source uses |
| Exact 26 exported symbol names (4 Objective-C classes, 4 metaclasses, 18 `bridge_xpc_connection_*` globals, 0 ivars) | Rung 5 | Exported symbol names only |
| Kinds, signatures, and behavior of 18 `bridge_xpc_connection_*` globals (stubs returning `NULL`) | GUESS | Presence observed in Darling guest black-box probe (not dereferenced or called) |
| Direct superclasses (`NSObject` for `BridgeXPCConnection` and `BridgeXPCListener`; `BridgeXPCConnection` for `BridgeXPCSynchronousConnection`; `BridgeXPCListener` for `BridgeXPCSynchronousListener`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` (`BridgeXPCConnection`: `120`, `BridgeXPCListener`: `88`, `BridgeXPCSynchronousConnection`: `216`, `BridgeXPCSynchronousListener`: `96`) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of all 4 classes remain unknown.
