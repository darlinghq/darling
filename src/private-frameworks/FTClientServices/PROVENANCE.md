# FTClientServices.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 800.0.0`). Provides link/load compatibility, observed `NSString` constants, and `<darling-stub-forwarding.h>` forwarding only, not FaceTime or iMessage availability behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `FTClientServices`, `LC_ID_DYLIB` `compatibility_version 1.0.0`, `current_version 800.0.0` | Rung 5 | Reference Mach-O metadata |
| Bundle version `A` | GUESS | Standard framework layout convention (unrecorded in reference metadata) |
| Linked `LC_LOAD_DYLIB` deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`) | Rung 5 | Reference Mach-O load command list (minimized subset for stub scope) |
| Omitted `CommonUtilities`, `CoreFoundation`, `CoreServices`, `FTServices`, `IMFoundation`, `Marco`, and `libtidy.A.dylib` direct load deps | Rung 5 / GUESS | Presence in reference metadata (Rung 5); omission rationale for minimal stub (`GUESS`) |
| Exact 11 exported symbol names (1 Objective-C class, 1 metaclass, 7 string constants, 2 stub globals, 0 ivars) | Rung 5 | Reference Mach-O export metadata (names only) |
| Values of 7 `NSString` constants (`FTCServiceAvailabilityAvailabilityKey`, `FTCServiceAvailabilityDidChangeNotification`, `FTCServiceAvailabilityServiceTypeKey`, `FTCServiceNameCalling`, `FTCServiceNameFaceTime`, `FTCServiceNameMadrid`, `FTCServiceNameiMessage`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Pointer aliasing between `FTCServiceNameMadrid` and `FTCServiceNameiMessage` (both `@"iMessage"`) | GUESS | Only string values were observed; pointer identity is unspecified |
| Kinds, signatures, and behavior of `FTCServiceNameForServiceType` and `FTCServiceTypeForServiceName` (stubs returning `NULL`) | GUESS | Presence observed in Darling guest black-box probe (not dereferenced or called) |
| Direct superclass `NSObject` for `FTCServiceAvailabilityCenter` | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` (`FTCServiceAvailabilityCenter`: `16`) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of `FTCServiceAvailabilityCenter` remain unknown.
