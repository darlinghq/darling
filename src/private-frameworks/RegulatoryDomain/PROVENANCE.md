# RegulatoryDomain.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, verified string constants, placeholder constants/C stubs, and `<darling-stub-forwarding.h>` forwarding only, not macOS regulatory domain or daemon semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name, version `A`, `LC_ID_DYLIB` `1.0.0`/`1.0.0`, 4 kept load deps (`Foundation`, `libobjc.A.dylib`, `libSystem.B.dylib`, `CoreFoundation`); 16 upstream deps omitted (`CoreAnalytics`, `Security`, `LocalStatusKit`, and 13 `libswift*`) | Rung 5 | Export trie and load command metadata |
| 31 exported symbol names (3 classes, 3 metaclasses, 0 `_OBJC_IVAR_$_*`, 0 Swift exports, 4 string constants, 5 `kRDPriority*` constants, 16 `_RD*` C functions) | Rung 5 | Export trie (names only) |
| `_OBJC_CLASS_$_RDEstimate` bound by `HealthKit.framework`, `CoreCDPInternal.framework`, and `IMSharedUtilities.framework`; `_kRegulatoryDomainUpdateNotification` bound by `HealthKit.framework` and `IMSharedUtilities.framework`; `_kRDPriorityServingCellMCC` bound by `HealthKit.framework` | Rung 5 | dyld bind table |
| Direct superclass `NSObject`, 64-bit upstream `instanceSize` (`88`, `32`, `16` bytes, recorded as provenance only and not mimicked with fabricated ivars), exact UTF-8 values of 4 string constants, and non-ObjC / fault status of 5 `kRDPriority*` constants | Rung 4 | Clean-room guest probe (`dlopen`, Objective-C runtime class metadata, and `dlsym` string values) |
| Declared type of 4 string constants (`NSString * const`) | GUESS | Probe reported constant values only |
| 5 `kRDPriority*` constants (`const int`, value `0`) | GUESS | Probe reported non-ObjC or fault; revisit if bound caller expects wider storage or non-zero values |
| 16 `_RD*` C functions (`void *(void)`, errno-preserving `stderr` logging, returning `NULL` / `0`) | GUESS | Export trie names only; signatures, parameters, return types, and side effects unknown |
| Forwarding-stub behavior (`DarlingStubMethodSignature` fallback, `+`/`-`-tagged `NSLog` forwarding returning `nil`/`0`, MRC) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero methods, properties, protocols, or ivars are fabricated.
