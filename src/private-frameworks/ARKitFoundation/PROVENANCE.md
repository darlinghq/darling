# ARKitFoundation.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS ARKit gaze, eye-tracking, calibration, enrollment, or adaptive-registration semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name `ARKitFoundation` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`), `CoreFoundation` (the class of constant strings) | Own code | What this stub's source uses |
| Bundle version letter `A` | GUESS (Rung 6) | Standard Darling versioned framework layout |
| 157 exported symbol names (7 classes, 7 metaclasses, 0 `_OBJC_IVAR_$_*`, 3 string constants, 2 version symbols, 138 C functions) | Rung 5 | Exported symbol names only |
| Direct superclass `NSObject`, 0 ivar exports (LP64 `instanceSize` 16..216 bytes not mimicked), and exact UTF-8 values of 3 string constants | Rung 4 | Clean-room API-boundary probe `G-batch6-consts 05l` (`dlopen` `rc=0` in a Darling guest, Objective-C runtime class metadata, and `dlsym` string values) |
| `_ARKitFoundationVersionNumber` (`const double`, `1.0`) and `_ARKitFoundationVersionString` (`const unsigned char[]`, `"1.0.0"`) | GUESS | Upstream values were not probed; placeholder values |
| 138 C function stubs (errno-preserving, `stderr`-logging `"Stub called:"`, returning `NULL`); `_ARGazeDataDictionaryClassesSet` kind (function vs. data) unconfirmed; `_ARGazeGetSize`, `_AREyeGetSize`, `_ARDeviceWornGetSize`, and `_ARGazeCoachingGetSize` returning `0` vs. non-zero allocation size unknown | GUESS | Exported symbol names only; signatures, parameter counts, return types, and layouts unknown |
| Forwarding-stub behavior (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC, `[super methodSignatureForSelector:]` first) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero ivars, methods, properties, or protocols beyond forwarding are fabricated.
