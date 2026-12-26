# BridgeXPC.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 39.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not BridgeXPC connection or listener IPC behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `BridgeXPC`, `LC_ID_DYLIB` `compatibility_version 1.0.0`, `current_version 39.0.0` | Rung 5 | Reference Mach-O metadata |
| Bundle version `A` | GUESS | Standard framework layout convention (unrecorded in reference metadata) |
| Linked `LC_LOAD_DYLIB` deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`) | Rung 5 | Reference Mach-O load command list (minimized subset for stub scope) |
| Omitted `RemoteServiceDiscovery` (upward), `Network`, `EmbeddedOSSupportHost`, `MultiverseSupport`, and `CoreFoundation` direct load deps | Rung 5 / GUESS | Presence in reference metadata (Rung 5); omission rationale for minimal stub (`GUESS`) |
| Exact 26 exported symbol names (4 Objective-C classes, 4 metaclasses, 18 `bridge_xpc_connection_*` globals, 0 ivars) | Rung 5 | Reference Mach-O export metadata (names only) |
| Kinds, signatures, and behavior of 18 `bridge_xpc_connection_*` globals (stubs returning `NULL`) | GUESS | Presence observed in Darling guest black-box probe (not dereferenced or called) |
| Direct superclasses (`NSObject` for `BridgeXPCConnection` and `BridgeXPCListener`; `BridgeXPCConnection` for `BridgeXPCSynchronousConnection`; `BridgeXPCListener` for `BridgeXPCSynchronousListener`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` (`BridgeXPCConnection`: `120`, `BridgeXPCListener`: `88`, `BridgeXPCSynchronousConnection`: `216`, `BridgeXPCSynchronousListener`: `96`) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of all 4 classes remain unknown.
