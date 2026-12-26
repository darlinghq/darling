# ARKitFoundation.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS ARKit gaze, eye-tracking, calibration, enrollment, or adaptive-registration semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name, `compatibility_version 1.0.0`, `current_version 1.0.0`, and 4 `LC_LOAD_DYLIB` deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation`, `CoreFoundation`) | Rung 5 | Export trie / load command metadata |
| Bundle version letter `A` | GUESS (Rung 6) | Standard Darling versioned framework layout; upstream version letter not recorded |
| 157 exported symbol names (7 classes, 7 metaclasses, 0 `_OBJC_IVAR_$_*`, 3 string constants, 2 version symbols, 138 C functions) | Rung 5 | Export trie (names only) |
| 22 symbols statically bound by `ARKitCore` (strict subset of the 138 C exports) | Rung 5 | dyld bind table |
| Direct superclass `NSObject`, 0 ivar exports (LP64 `instanceSize` 16..216 bytes not mimicked), and exact UTF-8 values of 3 string constants | Rung 4 | Clean-room API-boundary probe `G-batch6-consts 05l` (`dlopen` `rc=0` in a Darling guest, Objective-C runtime class metadata, and `dlsym` string values) |
| `_ARKitFoundationVersionNumber` (`const double`, `1.0`) and `_ARKitFoundationVersionString` (`const unsigned char[]`, `"1.0.0"`) | GUESS | Upstream values were not probed; placeholder values |
| 138 C function stubs (errno-preserving, `stderr`-logging `"Stub called:"`, returning `NULL`); `_ARGazeDataDictionaryClassesSet` kind (function vs. data) unconfirmed; `_ARGazeGetSize`, `_AREyeGetSize`, `_ARDeviceWornGetSize`, and `_ARGazeCoachingGetSize` returning `0` vs. non-zero allocation size unknown | GUESS | Export trie names only; signatures, parameter counts, return types, and layouts unknown |
| Forwarding-stub behavior (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC, `[super methodSignatureForSelector:]` first) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero ivars, methods, properties, or protocols beyond forwarding are fabricated.
