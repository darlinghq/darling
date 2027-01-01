# RTCReporting.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 33 `NSString` constants, 17 other symbols, and minimal catch-all forwarding for 6 `NSObject` classes only, not RTCReporting functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `RTCReporting` | Rung 5 | The SDK's `RTCReporting.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `RTCReporting.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 62 exported symbol names (6 classes, 6 metaclasses, 33 `NSString` constants, 17 other symbols, 0 ivars) | Rung 5 | The C names and Objective-C classes in the SDK's `RTCReporting.tbd`; its 5 instance variable offsets and 282 Swift names are not provided |
| Values of 33 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| 17 functions without known signature (`RTCReportingCloseEphemeralSessionWithSessionId`, `RTCReportingCreateEphemeralSessionWithSessionInfo`, `RTCReportingCreateHierarchyTokenFromParentToken`, `RTCReportingFetchStatesWithUserInfo`, `RTCReportingFlushMessages`, `RTCReportingFlushMessagesWithCompletion`, `RTCReportingInitWithSessionInfo`, `RTCReportingInitWithSessionInfoDict`, `RTCReportingSendMessageWithDictionary`, `RTCReportingSendMessageWithError`, `RTCReportingSendOneMessageWithDictionary`, `RTCReportingSetMessageBlock`, `RTCReportingStartConfiguration`, `RTCReportingUpdateSharedDataForKey`, `RTCReportingUpdateSharedDataWithDictionary`, `RTCReportingUploadLogWithArray`, `RTC_relaxSessions`), returning `NULL` | Rung 4 for the page kind, GUESS for being functions, signatures and results | Darling guest black-box runtime probe: executable page |
| Direct superclass `NSObject` of all 6 classes | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `160` bytes across the 6 classes; 5 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
The guest probe saw `RTCSecureHierarchyToken` conform to `NSCoding` and `NSSecureCoding`; in this stub it does not.
Internal layout, properties, protocols, methods of all 6 classes, and the meaning of the 17 other symbols remain unknown.
