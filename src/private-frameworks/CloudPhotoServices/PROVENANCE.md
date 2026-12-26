# CloudPhotoServices.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 860.0.170`). Provides link/load compatibility, observed `NSString` constants, and `<darling-stub-forwarding.h>` forwarding only, not photo conversion or cloud photo services behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `CloudPhotoServices`, `LC_ID_DYLIB` `compatibility_version 1.0.0`, `current_version 860.0.170` | Rung 5 | Reference Mach-O metadata |
| Bundle version `A` | GUESS | Standard framework layout convention (unrecorded in reference metadata) |
| Linked `LC_LOAD_DYLIB` deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`) | Rung 5 | Reference Mach-O load command list (minimized subset for stub scope) |
| Omitted `AVFoundation`, `CloudPhotoLibrary`, `CoreGraphics`, `ImageIO`, `MediaConversionService`, `PhotosFormats`, `UniformTypeIdentifiers`, and `CoreFoundation` direct load deps | Rung 5 / GUESS | Presence in reference metadata (Rung 5); omission rationale for minimal stub (`GUESS`) |
| Exact 22 exported symbol names (2 Objective-C classes, 2 metaclasses, 15 string constants, 3 presence-only globals, 0 ivars) | Rung 5 | Reference Mach-O export metadata (names only) |
| Values of 15 `NSString` constants (incl. `CloudPhotoServicesOptionRequestReasonKey` -> `"CloudPhotoServicesRequestReasonKey"` and `CloudPhotoServicesVideoConversionPowerEfficiencyOverrideUserDefaultsKey` -> `"CloudPhotoServicesVideoConversionPowerEfficiencyOverride"`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Types/values/kinds of `CloudPhotoServicesRetryCount`, `CloudPhotoServicesRetryDelay` (`int64_t = 0`), and `_logDropDerivatives` (stub returning `NULL`) | GUESS | Presence observed in Darling guest black-box probe (not dereferenced) |
| Direct superclass `NSObject` and observed LP64 `instanceSize` (`8`) for `CloudPhotoServices` and `CloudPhotoServicesUtilities` | Rung 4 | Darling guest black-box runtime probe (instanceSize noted for reference only; NOT mimicked or padded) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of both classes remain unknown.
