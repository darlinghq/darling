# AcousticMaterials.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS acoustic material lookup, database I/O, or semantic mapping semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name `AcousticMaterials` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`), `CoreFoundation` (the class of constant strings) | Own code | What this stub's source uses |
| 38 exported symbol names (5 classes, 5 metaclasses, 0 `_OBJC_IVAR_$_*`, 12 string constants, 2 version symbols, 5 `DBIO*` symbols, 4 helper symbols, `__ZeqRK13semantic_pairS1_`, 4 global/cache symbols) | Rung 5 | Exported symbol names only |
| Direct superclass `NSObject`, 64-bit `instanceSize` (`72`, `8`, `72`, `96`, `128`; not emulated), and exact UTF-8 values of 12 string constants | Rung 4 | Clean-room guest probe (`dlopen`, Objective-C runtime class metadata, and `dlsym` string values) |
| `_AcousticMaterialsVersionNumber` (`const double`, `0.0`) and `_AcousticMaterialsVersionString` (`const unsigned char[]`, `{ 0 }`) | GUESS | Upstream values were not probed; standard placeholders |
| 5 `DBIO*` and 4 helper C stubs (errno-preserving, `stderr`-logging, returning `NULL`); `_DBIODatabaseValidatedWithoutError` kind (function vs. global) unconfirmed | GUESS | Exported symbol names only; exact signatures, parameter counts, and return types unknown |
| `__ZeqRK13semantic_pairS1_` (exported via C `__asm__` alias, errno-preserving, `stderr`-logging, returning `NULL`) | GUESS | Exported symbol name only; `semantic_pair` layout and return type unknown |
| `_SemanticsTableCached`, `__dbPtr`, `__defaultMaterial`, `__parameterFilter` (zero-initialized `void *` placeholders) | GUESS | Exported symbol names only; types, sizes, mutability, pointee layouts, and initial values unknown |
| Forwarding-stub behavior (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC, `[super methodSignatureForSelector:]` first) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero ivars, methods, properties, or protocols beyond forwarding are fabricated.
