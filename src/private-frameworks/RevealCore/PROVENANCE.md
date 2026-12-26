# RevealCore.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS RevealCore semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name, version `A`, `LC_ID_DYLIB` `1.0.0`/`1.0.0` | Rung 5 | Export trie / load command metadata |
| 12 exported symbol names (4 classes, 4 metaclasses, 2 string constants, 2 version symbols; 0 `_OBJC_IVAR_$_*`) | Rung 5 | Export trie (names only) |
| 4 symbols bound by Notes (`VisionKitCore.framework`) | Rung 5 | dyld bind table |
| Direct superclass `NSObject` for all 4 classes and exact UTF-8 values of both `NSString * const` exports | Rung 4 | Clean-room guest probe (`G-batch3-consts`) |
| `RevealCoreVersionNumber` (`1.0`) and `RevealCoreVersionString` (`"@(#)PROGRAM:RevealCore\n"`) | GUESS | Exact values unknown |
| Forwarding-stub behaviour (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

`NaturalLanguage.framework` and `DataDetectorsCore.framework` provide none of the 12 exports or `NSObject` and are omitted from build dependencies. Zero ivars, properties, or selectors beyond forwarding are fabricated.
