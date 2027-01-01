# JetPack.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS JetPack container, compression, cryptographic, or C++ ABI semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name `JetPack` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSInvocation`), `CoreFoundation` (the class of constant strings) | Own code | What this stub's source uses |
| Framework bundle version directory letter `A` | GUESS | Standard macOS and Darling framework bundle convention |
| 161 exported symbol names (7 classes, 7 metaclasses, 0 `_OBJC_IVAR_$_*`, 23 C functions, 2 version symbols, 86 `__ZN7JetPack*` callables, 12 `__ZTI*`, 12 `__ZTS*`, 12 `__ZTV*`) | Rung 5 | Exported symbol names only |
| Direct superclasses (`JPStream`, `JPFileEntry`, `JPReader`, `JPSignatureVerifier` inherit from `NSObject`; `JPCallbackStream`, `JPDataStream`, `JPFileStream` inherit from `JPStream`) and probed LP64 `instanceSize` values (`24`, `32`, `40`, `48`; not emulated) | Rung 4 | Clean-room guest probe `G-batch6-consts 05l` |
| `_JetPackVersionNumber` (`const double`, `1.0`) and `_JetPackVersionString` (`const unsigned char[]`, `"1.0.0"`) | GUESS | Not probed; placeholders matching this stub's version `1.0.0` |
| 23 C function stubs (22 `_JetPack*` and `_readStreamCallback`) and 86 `__ZN7JetPack*` C++ callable stubs (`void *(void)`, errno-preserving, `write(STDERR_FILENO)` logging `"Stub called: <sym>"`, returning `NULL`) | GUESS | Exported symbol names only; exact signatures, parameter roles, return types, ownership, and error propagation unknown |
| 36 C++ RTTI/vtable placeholders (12 `__ZTI*` zeroed 2-pointer arrays, 12 `__ZTV*` zeroed 4-pointer arrays, 12 `__ZTS*` null-terminated suffix strings) | GUESS | Exported symbol names only; real C++ ABI layouts and contents unknown; not safe for `dynamic_cast`, `typeid`, virtual dispatch, or exception matching |
| Forwarding-stub behavior (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC `-fno-objc-arc`, `[super methodSignatureForSelector:]` first on `+` and `-`) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero ivars, methods, properties, or protocols beyond forwarding are fabricated.
