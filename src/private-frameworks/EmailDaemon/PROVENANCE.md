# EmailDaemon.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 203 `NSString` constants, 32 other symbols, and minimal catch-all forwarding for 292 classes only, not EmailDaemon functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `EmailDaemon` | Rung 5 | The SDK's `EmailDaemon.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `EmailDaemon.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, superclass `NSValueTransformer`, and the class of constant strings through its re-export of `CoreFoundation`), `CoreData` (superclass `NSManagedObject`), `Email` (superclass `EMRepositoryObject`) | Own code | What this stub's source uses |
| Exact 819 exported symbol names (292 classes, 292 metaclasses, 203 `NSString` constants, 32 other symbols, 0 ivars) | Rung 5 | The names in the SDK's `EmailDaemon.tbd`, except those named at the end |
| Values of 203 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| 32 functions without known signature (`EDAttachmentsLog`, `EDCategoryPowerLogDidCreateInstance`, `EDDescriptionForConversationFlags`, `EDIndexableItemCompare`, `EDLibraryLog`, `EDRemindMeLog`, `EDSenderLog`, `EDUserNotificationCenterLog`, `_ef_log_EDAddBrandIndicatorEvidenceTableUpgradeStep`, `_ef_log_EDBIMIManager`, `_ef_log_EDBusinessCloudStorage`, `_ef_log_EDDataDetectionPersistence`, `_ef_log_EDGroupedSenderQueryHandler`, `_ef_log_EDMailDropMetadataGenerator`, `_ef_log_EDMailboxProvider`, `_ef_log_EDMarkCertificateVerifier`, `_ef_log_EDMessageAuthenticator`, `_ef_log_EDPersistenceDatabaseConnectionPool`, `_ef_log_EDPopulateSendersTableMigrationStep`, `_ef_log_EDRemoteContentCacheConfiguration`, `_ef_log_EDRemoteContentManager`, `_ef_log_EDRemoteContentPersistence`, `_ef_log_EDRichLinkPersistence`, `_ef_log_EDSpotlightDaemonClient`, `_ef_log_EDSyncableSettings`, `_ef_log_EDWebContentParser`, `_expandForComparisonPredicate`, `_expandForCompoundPredicate`, `_expandPredicate`, `_groupMessagesBySender`, `fuzzedCountForCount`, `fuzzedIntervalForInterval`), returning `NULL` | Rung 4 for the page kind, GUESS for being functions, signatures and results | Darling guest black-box runtime probe: executable page |
| Direct superclass `NSObject` of 283 classes; `EDMessageRepositoryQueryHandler` of 4; `EMRepositoryObject` of 1; `NSManagedObject` of 2; `NSValueTransformer` of 1; `_EDWrappedMessage` of 1 (`include/EmailDaemon/EmailDaemon.h` declares which) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `376` bytes across the 292 classes; 220 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero and keeps `errno`; an unknown initializer returns what `[super init]` returns | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`); Mail sends `-[EDServer initWithDaemonInterfaceFactory:listener:]` in a Darling guest and got `nil` |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
The guest probe saw 11 of the classes conform to `NSCopying`, `NSMutableCopying`, `NSCoding` or `NSSecureCoding` (`EDCoreAnalyticAccountMapper`, `EDGroupedSender`, `EDInMemoryThread`, `EDMessageCategorizationResultMetadata`, `EDOverrideRuleRecord`, `EDPersistedAttachmentID`, `EDPersistedBIMIInfo`, `EDPersistedMessageID`, `EDPersistedRichLinkID`, `_EDMessageQueryHelperEntry`, `_EDThreadPositionChangeSet`); in this stub they do not.
Internal layout, properties, protocols, methods of all 292 classes, and the meaning of the 32 other symbols remain unknown. The functions return `NULL`, so a caller that expects a structure or a floating-point result gets an undefined value.
Left out, because Mail does not import them: 14 names on executable pages that are numbers by their names, with unknown type and value (`EDInteractionEventLogVersion`, `EDMessageBatchSize`, `EDMessageRepositoryOneShotBatchSize`, `EDMessageRepositoryOneShotMaxInitialSize`, `EDNoMessageLimit`, `EDSearchableIndexMaxAttachmentItemsToIndexPerBatch`, `EDSearchableIndexMaxRichLinkItemsToIndexPerBatch`, `kEDSearchableIndexAllowRefreshQueueSize`, `kEDSearchableIndexMaximumBodySizeForBodyIndexing`, `kEDSearchableIndexMaximumPendingItemLimit`, `kEDSearchableIndexMaximumTotalBodySizeForSingleBatch`, `kMaximumNumberOfMessageIdsToSync`, `kRandomSelectionPercentage`, `kSelectionPercentage`); `EDWidgetUpdateActivityIdentifier`, `kBucketValues` and `signalDonationInterval`, which are not strings; `EDSearchableIndexClientState`, `EDIconDecorationTyperKey` and `kEDSearchableIndexTransactionAttributeKey`, which the guest did not have; the instance variable offsets; the Swift class `EDSearchableNewMessageItem`; and the Swift names, except those of one type (next section).

## Swift: `MailMessageEntityID`

`swift/MailMessageEntityID.swift` is built when Darling is built with Swift. It adds 33 Swift names to the 819 names above, and links `libswiftCore` and `libswiftFoundation`.

| Fact | Rung | Source |
|---|---|---|
| Names and types: 33 of the 35 names of this type in the SDK's `EmailDaemon.tbd`, 11 of which Mail imports. The other two are initializers that take a `CSSearchableItemAttributeSet` | Rung 5 | The mangled names |
| `delimiter`, both versions, the text of an identifier, the texts `1` to `4` for the protection classes, `bundleID`, and that a changed property leaves the others alone | Rung 4 | Results of these calls with made-up values in a Darling guest |
| Reading an identifier: exactly five fields, which may be empty; a third field other than `1` to `4` (also `02` or `+2`) means `completeUntilFirstUserAuthentication` | Rung 4 | As above |
| Writing an identifier: an unknown protection class is written as `3`; a `%` in a part is not escaped, so the result cannot be read | Rung 4 | As above |
| `init(using:)` logs and gives empty parts, so all messages get the identifier `1%1%3%%`; not covered by the test | Own choice | Darling's `EMMessage` has nothing to read |
