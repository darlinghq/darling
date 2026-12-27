# DataAccessExpress.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 286 `NSString` constants, 29 other symbols, and minimal catch-all forwarding for 36 classes only, not DataAccessExpress functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `DataAccessExpress` | Rung 5 | The SDK's `DataAccessExpress.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `DataAccessExpress.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 387 exported symbol names (36 classes, 36 metaclasses, 286 `NSString` constants, 29 other symbols, 0 ivars) | Rung 5 | All names in the SDK's `DataAccessExpress.tbd` |
| Values of 286 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| 26 functions without known signature (`DACPLoggingAddCustomLogConfiguration`, `DACPLoggingAddCustomLogFile`, `DACPLoggingAppendDataToLogFile`, `DACPLoggingCustomMaxConsoleLevel`, `DACPLoggingCustomMaxLogFileLevel`, `DACPLoggingFlush`, `DACPLoggingSetCustomCreateConsoleLogFormatBlock`, `DACPLoggingSetCustomCreateFileLogFormatBlock`, `DACPLoggingSetCustomMaxConsoleLevel`, `DACPLoggingSetCustomMaxLogFileLevel`, `DACPLoggingSlurpFileIntoLogFile`, `DACustomLogDirectory`, `DAECalendarAvailabilityTypeAsString`, `DALogSimulateCrashReport`, `DALoggingwithCategory`, `DAMigrateLogsIfNeeded`, `DAShouldLogPassword`, `_CPLog_to_os_log_type`, `_DACPLoggingCustomMaxConsoleLevel`, `_DACPLoggingCustomMaxLogFileLevel`, `_DANewLog`, `getDALogLevel`, `getDAOutputLevel`, `setDALogLevel`, `setDALogOutputLevel`, `shouldDALogAtLevel`), returning `NULL` | Rung 4 for the page kind, GUESS for being functions, signatures and results | Darling guest black-box runtime probe: executable page |
| 3 placeholder data symbols (`DataAccessDaemonShutdownRequestNoteName`, `_DACPLoggingMaxAcceptedLevel`, `kBehaviorOptionsChangedNotification`) | Rung 4 for the page kind, GUESS for being data (where the page is executable), type and value | Darling guest black-box runtime probe: a data page without a string, or an executable page, which also holds constants, and a name that reads like a constant's. The placeholders are zero unless the end of this file says otherwise |
| Direct superclass `NSObject` of 33 classes; `DAContactsSearchQuery` derives from `DASearchQuery`, `DAMailboxSearchQuery` derives from `DASearchQuery`, `DAOofSettingsInfo` derives from `DAOofParams` | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `296` bytes across the 36 classes; 33 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
The guest probe saw some of the classes conform to `NSCopying`, `NSCoding` or `NSSecureCoding`; in this stub they do not.
Internal layout, properties, protocols, methods of all 36 classes, and the meaning of the 29 other symbols remain unknown. The functions return `NULL`, so a caller that expects a structure or a floating-point result gets an undefined value.
