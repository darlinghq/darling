# PDS.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS PDS registration, XPC, or logging semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name `PDS` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`), `CoreFoundation` (the class of constant strings) | Own code | What this stub's source uses |
| Bundle version `A` | GUESS | Standard macOS framework convention |
| 29 exported symbol names (8 classes, 8 metaclasses, 0 `_OBJC_IVAR_$_*`, 8 string constants, 1 non-ObjC symbol, 4 C functions) | Rung 5 | Exported symbol names only |
| Direct superclass `NSObject` for all 8 classes, exact UTF-8 values of 8 `NSString * const` exports | Rung 4 | Darling guest probe (executed in a Darling guest, not on a bare macOS host) |
| LP64 `instanceSize` values observed: `PDSEntry=40`, `PDSRegistrar=24`, `PDSRegistration=32`, `PDSRemoteRegistry=8`, `PDSUser=24`, `PDSXPCAdapter=8`, `PDSXPCConnector=96`, `PDSXPCInterface=8` | Rung 4 | Darling guest probe; recorded for traceability only and NOT mimicked in stub |
| `_PDSHeartbeatMaintenanceXPCActivityIdentifier` exported as `const char * const = "com.apple.ids.pds.maintenanceCheck"` | Rung 4 | Darling guest C-string probe (executed in a Darling guest, not on a bare macOS host) |
| 4 C stubs (`PDSStringForEntryState`, `pds_defaultLog`, `pds_oversizedLog`, `pds_serverBagLog`) returning `NULL`, logging to `stderr` without `os_log`, saving/restoring `errno` | GUESS | Exported symbol names only; real signatures, parameter counts, and return types unknown |
| Forwarding-stub behavior (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC, superclass-first `methodSignatureForSelector:` on both `+` and `-`, `errno`-preserving invocation wrapper) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero ivars, methods, properties, or protocols beyond forwarding are fabricated.
