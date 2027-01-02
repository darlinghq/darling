# FTClientServices.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, observed `NSString` constants, and `<darling-stub-forwarding.h>` forwarding only, not FaceTime or iMessage availability behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `FTClientServices` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 11 exported symbol names (1 Objective-C class, 1 metaclass, 7 string constants, 2 stub globals, 0 ivars) | Rung 5 | Exported symbol names only |
| Values of 7 `NSString` constants (`FTCServiceAvailabilityAvailabilityKey`, `FTCServiceAvailabilityDidChangeNotification`, `FTCServiceAvailabilityServiceTypeKey`, `FTCServiceNameCalling`, `FTCServiceNameFaceTime`, `FTCServiceNameMadrid`, `FTCServiceNameiMessage`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Pointer aliasing between `FTCServiceNameMadrid` and `FTCServiceNameiMessage` (both `@"iMessage"`) | GUESS | Only string values were observed; pointer identity is unspecified |
| Kinds, signatures, and behavior of `FTCServiceNameForServiceType` and `FTCServiceTypeForServiceName` (stubs returning `NULL`) | GUESS | Presence observed in Darling guest black-box probe (not dereferenced or called) |
| Direct superclass `NSObject` for `FTCServiceAvailabilityCenter` | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` (`FTCServiceAvailabilityCenter`: `16`) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of `FTCServiceAvailabilityCenter` remain unknown.
