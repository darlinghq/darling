# PassKitMacHelperTemp.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not Apple Pay authorization, UI presentation, or ViewBridge service hosting.

| Fact | Rung | Source |
|---|---|---|
| Framework name `PassKitMacHelperTemp`, `LC_ID_DYLIB` `compatibility_version 1.0.0`, `current_version 1.0.0` | Rung 5 | Reference Mach-O metadata |
| Bundle version `A` | GUESS | Standard framework layout convention (unrecorded in reference metadata) |
| Linked `LC_LOAD_DYLIB` deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`, `AppKit.framework`, `ViewBridge.framework`) | Rung 5 | Reference Mach-O load command list (minimized subset supplying runtime and actual ObjC superclasses) |
| Omitted `CoreFoundation`, `CoreGraphics`, `PassKitCore`, `PassKitUIFoundation`, and `QuartzCore` direct load deps | Rung 5 / GUESS | Presence in reference metadata (Rung 5); omission rationale for minimal stub (`GUESS`) |
| Exact 16 exported symbol names (8 Objective-C classes, 8 metaclasses, 0 globals, 0 ivars) | Rung 5 | Reference Mach-O export metadata (names only) |
| Direct superclasses (`NSViewController` for `PKCatalystPaymentAuthorizationViewController` and `PKPaymentAuthorizationViewController`; `NSRemoteViewController` for `PKExtensionRemoteViewController`; `NSServiceViewController` for `PKExtensionServiceViewController`; `NSButton` for `PKPaymentButton`; `NSObject` for `PKMacSharedPaymentAuthorizationHostProtocolHandler`, `PKPaymentAuthorizationController`, and `PassKitMacHelper`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` (`PKCatalystPaymentAuthorizationViewController`: `240`, `PKExtensionRemoteViewController`: `144`, `PKExtensionServiceViewController`: `144`, `PKMacSharedPaymentAuthorizationHostProtocolHandler`: `40`, `PKPaymentAuthorizationController`: `64`, `PKPaymentAuthorizationViewController`: `240`, `PKPaymentButton`: `984`, `PassKitMacHelper`: `56`) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of all 8 classes remain unknown.
