# PassKitMacHelperTemp.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not Apple Pay authorization, UI presentation, or ViewBridge service hosting.

| Fact | Rung | Source |
|---|---|---|
| Framework name `PassKitMacHelperTemp` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`), `AppKit` (superclasses `NSViewController` and `NSButton`), `ViewBridge` (superclasses `NSRemoteViewController` and `NSServiceViewController`) | Own code | What this stub's source uses, with the superclasses from the guest probe |
| Exact 16 exported symbol names (8 Objective-C classes, 8 metaclasses, 0 globals, 0 ivars) | Rung 5 | Exported symbol names only |
| Direct superclasses (`NSViewController` for `PKCatalystPaymentAuthorizationViewController` and `PKPaymentAuthorizationViewController`; `NSRemoteViewController` for `PKExtensionRemoteViewController`; `NSServiceViewController` for `PKExtensionServiceViewController`; `NSButton` for `PKPaymentButton`; `NSObject` for `PKMacSharedPaymentAuthorizationHostProtocolHandler`, `PKPaymentAuthorizationController`, and `PassKitMacHelper`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` (`PKCatalystPaymentAuthorizationViewController`: `240`, `PKExtensionRemoteViewController`: `144`, `PKExtensionServiceViewController`: `144`, `PKMacSharedPaymentAuthorizationHostProtocolHandler`: `40`, `PKPaymentAuthorizationController`: `64`, `PKPaymentAuthorizationViewController`: `240`, `PKPaymentButton`: `984`, `PassKitMacHelper`: `56`) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of all 8 classes remain unknown.
