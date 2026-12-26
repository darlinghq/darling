# RevealCore.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS RevealCore semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name `RevealCore` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`), `CoreFoundation` (the class of constant strings) | Own code | What this stub's source uses |
| 12 exported symbol names (4 classes, 4 metaclasses, 2 string constants, 2 version symbols; 0 `_OBJC_IVAR_$_*`) | Rung 5 | Exported symbol names only |
| Direct superclass `NSObject` for all 4 classes and exact UTF-8 values of both `NSString * const` exports | Rung 4 | Clean-room guest probe (`G-batch3-consts`) |
| `RevealCoreVersionNumber` (`1.0`) and `RevealCoreVersionString` (`"@(#)PROGRAM:RevealCore\n"`) | GUESS | Exact values unknown |
| Forwarding-stub behaviour (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero ivars, properties, or selectors beyond forwarding are fabricated.
