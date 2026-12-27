# UserSafety.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, observed `NSString` constants, and `<darling-stub-forwarding.h>` forwarding only, not sensitivity analysis, entitlement checks, or managed-settings behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `UserSafety` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 17 exported symbol names (5 Objective-C classes, 5 metaclasses, 2 string constants, 1 non-ObjC global, 2 stub globals, 2 version globals, 0 ivars) | Rung 5 | Exported symbol names only |
| Values of `USErrorDomain` (`@"com.apple.UserSafety"`) and `kUserSafetyServiceEntitlement` (`@"com.apple.usersafety.service"`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Kind and value of `kUSLogSubsystem` (`const void * const` initialized to `NULL`) | GUESS | Observed as `TAGGED_OR_NON_OBJC` (not `NSString`) in Darling guest black-box probe; exact type/value unknown |
| Kinds, signatures, and behavior of `USError` and `USErrorCausedBy` (stubs returning `NULL`) | GUESS | Presence observed in Darling guest black-box probe (not dereferenced or called) |
| Types and values of `UserSafetyVersionNumber` (`double`, `1.0`) and `UserSafetyVersionString` (`const unsigned char[]` placeholder) | GUESS | Presence observed in Darling guest black-box probe (not dereferenced) |
| Direct superclass `NSObject` for all 5 classes (`USAnalysisEnablementSubscription`, `USEntitlements`, `USLog`, `USManagedSettingsReader`, `USSensitivityAnalyzer`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` (`USAnalysisEnablementSubscription`: `16`, `USEntitlements`: `8`, `USLog`: `8`, `USManagedSettingsReader`: `8`, `USSensitivityAnalyzer`: `32`) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of all 5 classes remain unknown.
