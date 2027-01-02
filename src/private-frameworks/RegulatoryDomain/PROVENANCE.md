# RegulatoryDomain.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, verified string constants, placeholder constants/C stubs, and `<darling-stub-forwarding.h>` forwarding only, not macOS regulatory domain or daemon semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name `RegulatoryDomain` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`), `CoreFoundation` (the class of constant strings) | Own code | What this stub's source uses |
| 31 exported symbol names (3 classes, 3 metaclasses, 0 `_OBJC_IVAR_$_*`, 0 Swift exports, 4 string constants, 5 `kRDPriority*` constants, 16 `_RD*` C functions) | Rung 5 | Exported symbol names only |
| Direct superclass `NSObject`, 64-bit upstream `instanceSize` (`88`, `32`, `16` bytes, recorded as provenance only and not mimicked with fabricated ivars), exact UTF-8 values of 4 string constants, and non-ObjC / fault status of 5 `kRDPriority*` constants | Rung 4 | Clean-room guest probe (`dlopen`, Objective-C runtime class metadata, and `dlsym` string values) |
| Declared type of 4 string constants (`NSString * const`) | GUESS | Probe reported constant values only |
| 5 `kRDPriority*` constants (`const int`, value `0`) | GUESS | Probe reported non-ObjC or fault; revisit if bound caller expects wider storage or non-zero values |
| 16 `_RD*` C functions (`void *(void)`, errno-preserving `stderr` logging, returning `NULL` / `0`) | GUESS | Exported symbol names only; signatures, parameters, return types, and side effects unknown |
| Forwarding-stub behavior (`DarlingStubMethodSignature` fallback, `+`/`-`-tagged `NSLog` forwarding returning `nil`/`0`, MRC) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero methods, properties, protocols, or ivars are fabricated.
