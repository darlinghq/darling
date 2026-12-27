# AccountsDaemon.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 26 `NSString` constants, 18 other symbols, and minimal catch-all forwarding for 34 classes only, not AccountsDaemon functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `AccountsDaemon` | Rung 5 | The SDK's `AccountsDaemon.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `AccountsDaemon.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, superclass `NSArray`, and the class of constant strings through its re-export of `CoreFoundation`), `Accounts` (superclass `ACAccountStore`) | Own code | What this stub's source uses |
| Exact 112 exported symbol names (34 classes, 34 metaclasses, 26 `NSString` constants, 18 other symbols, 0 ivars) | Rung 5 | The names in the SDK's `AccountsDaemon.tbd`, except those named at the end |
| Values of 26 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| 18 functions without known signature (`ACDAccountSyncAccountIsSyncable`, `ACDAccountSyncDevices`, `ACDAccountSyncEnabled`, `ACDAccountSyncMarkAccountCreated`, `ACDAccountSyncMarkAccountDeleted`, `ACDAccountSyncRemoveTombstones`, `ACDLogAccessRequest`, `ACDStringFromChangeType`, `CopyAccountNamesEnabledForDataType`, `CopyExternalSourcesEnabledForDataType`, `GetTetheredSyncingDisabledForDataType`, `SetAccountNameEnabledForDataType`, `SetExternalSourceEnabledForDataType`, `SetTetheredSyncingDisabledForDatatype`, `_ACDConnectionLogSystem`, `_ACDLogSystem`, `syncDataTypeForDataclass`, `tetheredSyncSourceTypeForDataType`), returning `NULL` | Rung 4 for the page kind, GUESS for being functions, signatures and results | Darling guest black-box runtime probe: executable page |
| Direct superclass `NSObject` of 31 classes; `ACAccountStore` of 1; `ACDAccountStore` of 1; `NSArray` of 1 (`include/AccountsDaemon/AccountsDaemon.h` declares which) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `240` bytes across the 34 classes; 25 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, methods of all 34 classes, and the meaning of the 18 other symbols remain unknown. The functions return `NULL`, so a caller that expects a structure or a floating-point result gets an undefined value.
Left out: the 90 Swift names and the three Swift classes (`ACDAnalyticsSender`, `ACDXPCEventPublisherWrapper`, `ACDAsyncAuthenticationPluginManager`) of the `.tbd`, and `ACDPluginLoader`, which the guest did not have.
