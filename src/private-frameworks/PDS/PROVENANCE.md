# PDS.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS PDS registration, XPC, or logging semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name, `LC_ID_DYLIB` `1.0.0`/`1.0.0`, install-name tail `PDS`, 5 upstream `LC_LOAD_DYLIB` entries (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`, `CoreFoundation.framework`, `IMFoundation`), plus static `os_log` imports (`libsystem_trace.dylib`) | Rung 5 | Export trie / Mach-O load-command metadata |
| Stub links only 4 core deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`, `CoreFoundation.framework`); omits `IMFoundation` and `libsystem_trace.dylib` | Rung 6 | Darling stub scope (no `os_log` calls; unused by forwarding stubs) |
| Bundle version `A` | GUESS | Not recorded in metadata inputs; standard macOS framework convention |
| 29 exported symbol names (8 classes, 8 metaclasses, 0 `_OBJC_IVAR_$_*`, 8 string constants, 1 non-ObjC symbol, 4 C functions) | Rung 5 | Export trie (names only) |
| `_OBJC_CLASS_$_PDSRegistrar`, `_OBJC_CLASS_$_PDSRegistration`, `_OBJC_CLASS_$_PDSUser` statically bound by `NotesShared` | Rung 5 | dyld bind table (Notes 04z arm-a); omits dynamic lookups |
| Direct superclass `NSObject` for all 8 classes, exact UTF-8 values of 8 `NSString * const` exports | Rung 4 | Darling guest probe `06b` (`rc=0`, executed in a Darling guest, not on a bare macOS host) |
| LP64 `instanceSize` values observed in probe `06b`: `PDSEntry=40`, `PDSRegistrar=24`, `PDSRegistration=32`, `PDSRemoteRegistry=8`, `PDSUser=24`, `PDSXPCAdapter=8`, `PDSXPCConnector=96`, `PDSXPCInterface=8` | Rung 4 | Darling guest probe `06b`; recorded for traceability only and NOT mimicked in stub |
| `_PDSHeartbeatMaintenanceXPCActivityIdentifier` placeholder `const char * const = NULL` | GUESS | Darling guest probe `06b` (Rung 4) returned `NON_OBJC_OR_FAULT`; follow-up C-string probe queued for `batch8` |
| 4 C stubs (`PDSStringForEntryState`, `pds_defaultLog`, `pds_oversizedLog`, `pds_serverBagLog`) returning `NULL`, logging to `stderr` without `os_log`, saving/restoring `errno` | GUESS | Export trie names only; real signatures, parameter counts, and return types unknown |
| Forwarding-stub behavior (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC, superclass-first `methodSignatureForSelector:` on both `+` and `-`, `errno`-preserving invocation wrapper) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero ivars, methods, properties, or protocols beyond forwarding are fabricated.
