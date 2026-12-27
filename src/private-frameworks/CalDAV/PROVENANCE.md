# CalDAV.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 162 `NSString` constants, 1 other symbol, and minimal catch-all forwarding for 108 classes only, not CalDAV functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `CalDAV` | Rung 5 | The SDK's `CalDAV.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `CalDAV.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`), `CoreDAV` (superclasses `CoreDAVBulkUploadTaskGroup`, `CoreDAVContainer`, `CoreDAVContainerInfoSyncTaskGroup`, `CoreDAVContainerInfoTaskGroup`, `CoreDAVContainerMultiGetTask`, `CoreDAVContainerSyncTaskGroup`, `CoreDAVDeleteTask`, `CoreDAVGetAccountPropertiesTaskGroup`, `CoreDAVGetTask`, `CoreDAVItem`, `CoreDAVItemWithHrefChildItem`, `CoreDAVItemWithNoChildren`, `CoreDAVLeafDataPayload`, `CoreDAVMultiMoveWithFallbackTaskGroup`, `CoreDAVMultiPutTask`, `CoreDAVPostTask`, `CoreDAVPrincipalPropertySearchTask`, `CoreDAVPropFindTask`, `CoreDAVPropertyFindBaseTask`, `CoreDAVPutTask`, `CoreDAVResourceTypeItem`, `CoreDAVTask`, `CoreDAVTaskGroup`) | Own code | What this stub's source uses |
| Exact 379 exported symbol names (108 classes, 108 metaclasses, 162 `NSString` constants, 1 other symbol, 0 ivars) | Rung 5 | The names in the SDK's `CalDAV.tbd`, except those named at the end |
| Values of 162 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| 1 placeholder data symbol (`kUnknownCalDAVServerVersion`) | Rung 4 for the page kind, GUESS for being data (where the page is executable), type and value | Darling guest black-box runtime probe: a data page without a string, or an executable page, which also holds constants, and a name that reads like a constant's. The placeholders are zero unless the end of this file says otherwise |
| Direct superclass `NSObject` of 11 classes; `CalDAVCalendarServerResourceChangeElement` of 4; `CalDAVConcreteServerVersion` of 6; `CalDAVContainerSyncTaskGroup` of 1; `CalDAVGetDelegatesBaseTaskGroup` of 2; `CalDAVItemWithRecurrenceChildren` of 3; `CalDAVOperation` of 3; `CalDAVScheduleTask` of 1; `CalDAVServerVersion` of 1; `CoreDAVBulkUploadTaskGroup` of 1; `CoreDAVContainer` of 1; `CoreDAVContainerInfoSyncTaskGroup` of 1; `CoreDAVContainerInfoTaskGroup` of 1; `CoreDAVContainerMultiGetTask` of 1; `CoreDAVContainerSyncTaskGroup` of 2; `CoreDAVDeleteTask` of 1; `CoreDAVGetAccountPropertiesTaskGroup` of 1; `CoreDAVGetTask` of 2; `CoreDAVItem` of 27; `CoreDAVItemWithHrefChildItem` of 1; `CoreDAVItemWithNoChildren` of 1; `CoreDAVLeafDataPayload` of 2; `CoreDAVMultiMoveWithFallbackTaskGroup` of 1; `CoreDAVMultiPutTask` of 1; `CoreDAVPostTask` of 6; `CoreDAVPrincipalPropertySearchTask` of 1; `CoreDAVPropFindTask` of 1; `CoreDAVPropertyFindBaseTask` of 2; `CoreDAVPutTask` of 1; `CoreDAVResourceTypeItem` of 1; `CoreDAVTask` of 2; `CoreDAVTaskGroup` of 18 (`include/CalDAV/CalDAV.h` declares which) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `432` bytes across the 108 classes; 105 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
The guest probe saw some of the classes conform to `NSCopying`, `NSCoding` or `NSSecureCoding`; in this stub they do not.
Internal layout, properties, protocols, methods of all 108 classes, and the meaning of the 1 other symbol remain unknown.
The 11 instance variable offsets (`OBJC_IVAR_$_...`) of the `.tbd` are not provided. None of the apps that were checked imports one.
`kUnknownCalDAVServerVersion` is a null pointer here; what it is on macOS is not known.
