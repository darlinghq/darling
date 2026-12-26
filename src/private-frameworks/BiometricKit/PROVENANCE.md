# BiometricKit.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS biometric matching, enrollment, sensor I/O, XPC transport, or persistence semantics.

| Fact | Rung | Source |
| --- | --- | --- |
| Framework name, `LC_ID_DYLIB` `1.0.0`/`1.0.0`, 7 upstream load deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation`, `CoreFoundation`, `RemoteServiceDiscovery`, `IOKit`, weak `libMobileGestalt.dylib`) | Rung 5 | Export trie / load command metadata |
| Framework bundle version `A`, stub omits `RemoteServiceDiscovery`, `IOKit`, and weak `libMobileGestalt.dylib` (4 minimal link deps) | Rung 6 | Darling stub scope (no hardware, XPC, or Gestalt calls) |
| 150 exported symbol names (45 classes, 45 metaclasses, 0 `_OBJC_IVAR_$_*`, 28 string constants, 32 C/other symbols, incl. verbatim `_absoluteToMiliseconds` and `__BKLogEventOrCode`) | Rung 5 | Export trie (names only) |
| `PassKitCore` statically binds `_OBJC_CLASS_$_BKDevice` and `_OBJC_CLASS_$_BKDeviceDescriptor` (lower bound; dynamic lookups omitted) | Rung 5 | dyld bind table |
| Direct superclasses for all 45 classes (31 direct `NSObject` roots, 14 non-`NSObject` subclasses) and exact UTF-8 values of 28 string constants; LP64 `instanceSize` values (incl. `BiometricKit` 7336) were observed but are not mimicked | Rung 4 | Clean-room guest probe (`dlopen`, ObjC runtime metadata, `dlsym` string values) |
| String constant runtime class (`NSString * const` vs `CFString`) and immutability | GUESS | Probe prints quoted literals without class metadata |
| 32 C/other symbols (kind function vs data, prototypes, arg counts/types, variadic status, nullability, ownership, calling conventions, return types, behavior); stubs log to `stderr`, preserve `errno`, return `NULL`/`0` | GUESS | Export trie names only |
| Omission of `BiometricKit` 7336-byte private ivar layout and other unexported ivars (0 ivars declared) | GUESS | Export trie has 0 `_OBJC_IVAR_$_*` exports |
| Forwarding-stub behavior (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC, `[super methodSignatureForSelector:]` first on `+` and `-` for all 45 classes) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero ivars, methods, properties, protocols, or version symbols beyond the exact 150 exports are fabricated.
