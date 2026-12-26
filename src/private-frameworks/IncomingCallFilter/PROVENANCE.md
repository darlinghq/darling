# IncomingCallFilter.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 800.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not call filtering behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `IncomingCallFilter`, `LC_ID_DYLIB` `compatibility_version 1.0.0`, `current_version 800.0.0` | Rung 5 | Reference Mach-O metadata |
| Bundle version `A` | GUESS | Standard framework layout convention (unrecorded in reference metadata) |
| Linked `LC_LOAD_DYLIB` deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`) | Rung 5 | Reference Mach-O load command list (minimized subset for stub scope) |
| Omitted `CommunicationsFilter.framework`, `CoreFoundation.framework`, and `IMFoundation.framework` direct load deps | Rung 5 / GUESS | Presence in reference metadata (Rung 5); omission rationale for minimal stub (`GUESS`) |
| Exact 13 exported symbol names (1 Objective-C class, 1 metaclass, 5 string constants, 6 presence-only symbols, 0 ivars) | Rung 5 | Reference Mach-O export metadata (names only) |
| Direct superclass `NSObject` for `ICFCallServer` and exact values of all 5 string constants (`kICFServiceIdentifierFaceTime`, `kICFServiceIdentifierFaceTimeAudio`, `kICFServiceIdentifierTelephony`, `kICFServiceIdentifierTelephonyRelay`, `kICFUnknownID`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` `32` for `ICFCallServer` | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Pointer type `NSString * const` for the 5 string constants | GUESS | Exact declared pointer type (`NSString * const` vs `CFStringRef`) unrecorded in reference metadata or probe |
| Signatures, data-vs-function kind, and `0`/`NULL` return for the 6 presence-only symbols (`ICFCallProviderShouldAllowIncomingCall`, `ICFCallProviderShouldAllowIncomingCallWithQueue`, `ICFRegisterCallFilterBlockWithIdentifier`, `ICFRegisterCallFilterResultBlockWithIdentifier`, `ICFUnregisterCallFilterBlockWithIdentifier`, `ICFUnregisterCallFilterResultBlockWithIdentifier`) | GUESS | Presence observed in Darling guest black-box probe; signatures, kinds, and semantics remain unknown |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, methods, callbacks, or IPC/XPC behavior beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of `ICFCallServer` and full contracts of the 6 presence-only symbols remain unknown.
