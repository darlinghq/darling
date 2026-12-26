# AcousticMaterials.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 24.0.1`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS acoustic material lookup, database I/O, or semantic mapping semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name, version `A`, `LC_ID_DYLIB` `1.0.0`/`24.0.1`, 6 upstream load deps (`Foundation`, `CoreFoundation`, `libobjc.A.dylib`, `libSystem.B.dylib`, `libsqlite3.dylib`, `libc++.1.dylib`) | Rung 5 | Export trie / load command metadata |
| Stub omits `libsqlite3.dylib` and `libc++.1.dylib` (4 minimal link deps) | Rung 6 | Darling stub scope (no SQLite I/O; sole C++ export emitted via `__asm__` alias on a C stub) |
| 38 exported symbol names (5 classes, 5 metaclasses, 0 `_OBJC_IVAR_$_*`, 12 string constants, 2 version symbols, 5 `DBIO*` symbols, 4 helper symbols, `__ZeqRK13semantic_pairS1_`, 4 global/cache symbols) | Rung 5 | Export trie (names only) |
| `_OBJC_CLASS_$_AMDatabase` and 7 string constants statically bound by `PHASE.framework` | Rung 5 | dyld bind table |
| Direct superclass `NSObject`, 64-bit `instanceSize` (`72`, `8`, `72`, `96`, `128`; not emulated), and exact UTF-8 values of 12 string constants | Rung 4 | Clean-room guest probe (`dlopen`, Objective-C runtime class metadata, and `dlsym` string values) |
| `_AcousticMaterialsVersionNumber` (`const double`, `0.0`) and `_AcousticMaterialsVersionString` (`const unsigned char[]`, `{ 0 }`) | GUESS | Upstream values were not probed; standard placeholders |
| 5 `DBIO*` and 4 helper C stubs (errno-preserving, `stderr`-logging, returning `NULL`); `_DBIODatabaseValidatedWithoutError` kind (function vs. global) unconfirmed | GUESS | Export trie names only; exact signatures, parameter counts, and return types unknown |
| `__ZeqRK13semantic_pairS1_` (exported via C `__asm__` alias, errno-preserving, `stderr`-logging, returning `NULL`) | GUESS | Export trie name only; `semantic_pair` layout and return type unknown |
| `_SemanticsTableCached`, `__dbPtr`, `__defaultMaterial`, `__parameterFilter` (zero-initialized `void *` placeholders) | GUESS | Export trie names only; types, sizes, mutability, pointee layouts, and initial values unknown |
| Forwarding-stub behavior (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC, `[super methodSignatureForSelector:]` first) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero ivars, methods, properties, or protocols beyond forwarding are fabricated.
