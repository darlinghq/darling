# SymptomShared.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, verified string constants, placeholder ivars and non-ObjC constants, and `<darling-stub-forwarding.h>` forwarding only, not macOS network advice, prediction, bandit learning, caching, or notification semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name `SymptomShared` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`), `CoreFoundation` (the class of constant strings) | Own code | What this stub's source uses |
| 49 exported symbol names (9 classes, 9 metaclasses, 21 `_OBJC_IVAR_$_NWNetworkOfInterest.*`, 8 `kNWPVarModel*` string constants, 2 `kDarwinNotification*` non-ObjC constants; no version symbols or C functions) | Rung 5 | Exported symbol names only |
| Direct superclasses (`NWPVarBandit : NWPVar`; the other 8 inherit from `NSObject`), T1 `instanceSize` values (`8, 32, 24, 152, 40, 112, 128, 48, 40` bytes for `FunctionalInterfaceUtils`, `NWAppAdvice`, `NWNetworkAdviceUpdate`, `NWNetworkOfInterest`, `NWNetworkPredictions`, `NWPVar`, `NWPVarBandit`, `NWPVarValueItem`, `SFCache`; not emulated), exact UTF-8 values of 8 `kNWPVarModel*` string constants, and `NON_OBJC_OR_FAULT` status of 2 `kDarwinNotification*` constants | Rung 4 | Clean-room guest probe (`G-batch4-consts 05e`) |
| 21 `NWNetworkOfInterest` ivar types (`int` placeholders, 4 bytes each), declaration order, alignment, and `@protected` access modifier | GUESS | Names from Rung 5; probed LP64 `instanceSize` 152 (144 above `NSObject`) is smaller than 21 x 8 = 168, so no ABI layout parity is claimed |
| 2 `kDarwinNotification*` constants (`const int`, value `0`) | GUESS | Rung 4 probe reported `NON_OBJC_OR_FAULT`; zero-initialized placeholders |
| Forwarding-stub behavior (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC, `[super methodSignatureForSelector:]` first) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero methods, properties, protocols, version symbols, or C functions beyond forwarding are fabricated.
