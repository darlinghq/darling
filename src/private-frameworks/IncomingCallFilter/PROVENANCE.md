# IncomingCallFilter.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not call filtering behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `IncomingCallFilter` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 13 exported symbol names (1 Objective-C class, 1 metaclass, 5 string constants, 6 presence-only symbols, 0 ivars) | Rung 5 | Exported symbol names only |
| Direct superclass `NSObject` for `ICFCallServer` and exact values of all 5 string constants (`kICFServiceIdentifierFaceTime`, `kICFServiceIdentifierFaceTimeAudio`, `kICFServiceIdentifierTelephony`, `kICFServiceIdentifierTelephonyRelay`, `kICFUnknownID`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` `32` for `ICFCallServer` | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Pointer type `NSString * const` for the 5 string constants | GUESS | Exact declared pointer type (`NSString * const` vs `CFStringRef`) not recorded by the probe |
| Signatures, data-vs-function kind, and `0`/`NULL` return for the 6 presence-only symbols (`ICFCallProviderShouldAllowIncomingCall`, `ICFCallProviderShouldAllowIncomingCallWithQueue`, `ICFRegisterCallFilterBlockWithIdentifier`, `ICFRegisterCallFilterResultBlockWithIdentifier`, `ICFUnregisterCallFilterBlockWithIdentifier`, `ICFUnregisterCallFilterResultBlockWithIdentifier`) | GUESS | Presence observed in Darling guest black-box probe; signatures, kinds, and semantics remain unknown |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, methods, callbacks, or IPC/XPC behavior beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of `ICFCallServer` and full contracts of the 6 presence-only symbols remain unknown.
