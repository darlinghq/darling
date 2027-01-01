# CloudPhotoServices.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, observed `NSString` constants, and `<darling-stub-forwarding.h>` forwarding only, not photo conversion or cloud photo services behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `CloudPhotoServices` | Rung 4 | Loaded by its path in the Darling guest probe |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`) | Own code | What this stub's source uses |
| Exact 22 exported symbol names (2 Objective-C classes, 2 metaclasses, 15 string constants, 3 presence-only globals, 0 ivars) | Rung 5 | Exported symbol names only |
| Values of 15 `NSString` constants (incl. `CloudPhotoServicesOptionRequestReasonKey` -> `"CloudPhotoServicesRequestReasonKey"` and `CloudPhotoServicesVideoConversionPowerEfficiencyOverrideUserDefaultsKey` -> `"CloudPhotoServicesVideoConversionPowerEfficiencyOverride"`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Types/values/kinds of `CloudPhotoServicesRetryCount`, `CloudPhotoServicesRetryDelay` (`int64_t = 0`), and `_logDropDerivatives` (stub returning `NULL`) | GUESS | Presence observed in Darling guest black-box probe (not dereferenced) |
| Direct superclass `NSObject` and observed LP64 `instanceSize` (`8`) for `CloudPhotoServices` and `CloudPhotoServicesUtilities` | Rung 4 | Darling guest black-box runtime probe (instanceSize noted for reference only; NOT mimicked or padded) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of both classes remain unknown.
