# Mail.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 206 `NSString` constants, 14 other symbols, and minimal catch-all forwarding for 81 classes only, not Mail functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `Mail` | Rung 5 | The SDK's `Mail.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `Mail.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, superclass `NSOperation`, and the class of constant strings through its re-export of `CoreFoundation`), `Email` (superclass `EMUserProfileProvider`), `EmailDaemon` (superclasses `EDCategorySubsystem`, `EDSearchableIndexItem`, `EDSearchableIndexManager`), `MailCore` (superclass `MCMessage`) | Own code | What this stub's source uses |
| Exact 382 exported symbol names (81 classes, 81 metaclasses, 206 `NSString` constants, 14 other symbols, 0 ivars) | Rung 5 | The names in the SDK's `Mail.tbd`, and `MFCriterionSearchContext` (2 of the 382) from the Mail app's imports; see the end |
| Values of 206 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| 4 functions without known signature (`MFAttachmentTypeForUTType`, `MFCompareFunctionForSortOrder`, `MFGetComparatorFromCompareFunction`, `MFMailDropLog`), returning `NULL` | Rung 4 for the page kind, GUESS for being functions, signatures and results | Darling guest black-box runtime probe: executable page |
| 10 numbers (`MFLibraryLoadConversationFlags` = 32, `MFLibraryLoadIncludeConversations` = 32768, `MFLibraryLoadIncludeToCCInfo` = 262144, `MFLibraryLoadLabels` = 16, `MFLibraryLoadMessageGlobalData` = 1048576, `MFLibraryLoadSender` = 4, `MFLibraryLoadSenderBucketData` = 2097152, `MFLibraryLoadSubject` = 2, `MFLibraryLoadTo` = 8, `MFPOPAccountDeleteMessagesOnServerIntervalDefaultValue` = 7) | Rung 4 for the first four bytes; GUESS for the type `long` and for its upper half being zero | Darling guest black-box runtime probe: four bytes were read by name |
| Direct superclass `NSObject` of 49 classes; `EDCategorySubsystem` of 1; `EDSearchableIndexItem` of 1; `EDSearchableIndexManager` of 1; `EMUserProfileProvider` of 1; `MCMessage` of 3; `MFAccount` of 2; `MFCriterion` of 1; `MFDeliveryAccount` of 2; `MFLibraryStore` of 2; `MFMailAccount` of 3; `MFMailbox` of 1; `MFMboxDocument` of 1; `MFMessageCriterion` of 1; `MFMessageStore` of 2; `MFRemoteStore` of 1; `MFRemoteStoreAccount` of 2; `MFRemoteStoreSizeEngine` of 2; `MFSizeEngine` of 2; `MFSyncedFile` of 2; `NSOperation` of 1 (`include/Mail/Mail.h` declares which) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `496` bytes across the 81 classes; 71 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
The guest probe saw 16 of the classes conform to `NSCopying`, `NSMutableCopying`, `NSCoding` or `NSSecureCoding` (`MFAccount`, `MFCriterion`, `MFCriterionSearchContext`, `MFDeliveryAccount`, `MFIMAPAccount`, `MFLibraryIMAPStore`, `MFLibraryMessage`, `MFMailAccount`, `MFMailbox`, `MFMboxDocument`, `MFMessageRouter`, `MFMessageRule`, `MFMessageStore`, `MFPOPAccount`, `MFRemoteStoreAccount`, `MFSignature`); in this stub they do not.
Internal layout, properties, protocols, methods of all 81 classes, and the meaning of the 14 other symbols remain unknown. The functions return `NULL`, so a caller that expects a structure or a floating-point result gets an undefined value.
The stub has the names that the Mail app imports and the superclasses of its classes, not the rest of the `.tbd`. `MFCriterionSearchContext` is not in the `.tbd`; its name comes from the imports of the app, and the guest had it.
