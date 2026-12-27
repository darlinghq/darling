# DataAccess.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 44 `NSString` constants, 28 other symbols, and minimal catch-all forwarding for 53 classes only, not DataAccess functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `DataAccess` | Rung 5 | The SDK's `DataAccess.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `DataAccess.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`), `DataAccessExpress` (superclasses `DADisableableObject`) | Own code | What this stub's source uses |
| Exact 178 exported symbol names (53 classes, 53 metaclasses, 44 `NSString` constants, 28 other symbols, 0 ivars) | Rung 5 | The names in the SDK's `DataAccess.tbd`, except those named at the end |
| Values of 44 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| 28 functions without known signature (`DAIsRunningInDataAccessD`, `DAMigrationIsNeeded`, `DAModelString`, `DAPerformMigrationOnMacOS`, `DAProductString`, `DAStringFromCalEntityType`, `DAUpdateMigrationVersion`, `DAUserAgent`, `DAWeakLinkClass`, `DAWeakLinkSymbol`, `_DASecCopyIdentityFromPersist`, `_DASecDeleteIdentityByPersistentRef`, `_DASecIdentityCopySSLClientAuthenticationChain`, `acDataclassForDADataclass`, `acDataclassesForDADataclasses`, `addNullRunLoopSourceForRunLoopAndModes`, `appBundleIDsForDADataclasses`, `areDADiagnosticsEnabled`, `daDataclassForACDataclass`, `daDataclassesForACDataclasses`, `daDeviceID`, `dataaccess_get_global_queue`, `runLoopModesToPerformDelayedSelectorsIn`, `setDAIsRunningInDataAccessD`, `sharedDAAccountStore`, `statusAndErrorIndicatePersistentFolderSyncFailure`, `statusAndErrorIndicateWeShouldTurnOnReachability`, `walkUpDAErrorChain`), returning `NULL` | Rung 4 for the page kind, GUESS for being functions, signatures and results | Darling guest black-box runtime probe: executable page |
| Direct superclass `NSObject` of 44 classes; `DAAction` of 3; `DADisableableObject` of 1; `DAMailboxRequest` of 5 (`include/DataAccess/DataAccess.h` declares which) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `168` bytes across the 53 classes; 43 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
The guest probe saw some of the classes conform to `NSCopying`, `NSCoding` or `NSSecureCoding`; in this stub they do not.
Internal layout, properties, protocols, methods of all 53 classes, and the meaning of the 28 other symbols remain unknown. The functions return `NULL`, so a caller that expects a structure or a floating-point result gets an undefined value.
The 13 instance variable offsets (`OBJC_IVAR_$_...`) of the `.tbd` are not provided. None of the apps that were checked imports one.
