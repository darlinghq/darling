# NotesShared.framework provenance

New code with only the Objective-C and C names that Notes imports from NotesShared, its main data layer. No class has methods of its own: the cloud, crypto, keychain and migration controllers do nothing and have no accounts, and persistence is not written.

The 392 Swift names are not here. They belong to the Swift sources of this framework, and so do `ICQuery`, `ICQueryResultsController`, which the import list also shows as Swift classes of this module.

| Fact | Source |
|---|---|
| Framework name, the exported names | Notes' import list |
| 60 constants are `NSString *const` | inferred from the name |
| `ICDateFilterRelativeRangeSelectionTypeValidCount`, `ICFilterTypeCount`, `ICFolderNameMaxLength` are integers | GUESS from `Count` and `MaxLength` |
| 10 names are functions; each logs once that it is not implemented and returns `NULL` | GUESS: the kind and the signature are not known |
| `ICNoteEntityName` is `ICNote` | inferred from the class name |
| `ICTTNS{Attachment,Link,WritingDirection}AttributeName` hold `NSAttachment`, `NSLink`, `NSWritingDirection` | inferred: the values of the public AppKit attributes with those names |
| Entity classes have no accessors: Core Data adds them from the model | public `NSManagedObject` behaviour |
| Bundle version `A`, `compatibility_version` and `current_version` `1.0.0`, `Info.plist` values | GUESS: Darling's defaults |

No Apple binary, model file, private header or cache was read or inspected.

## Inferred superclasses

| Class | Superclass | Reason |
|---|---|---|
| `ICCloudSyncingObject` | `NSManagedObject` | root of the stored model objects |
| `ICNoteContainer` | `ICCloudSyncingObject` | synced object that holds notes |
| `ICAccount` | `ICNoteContainer` | an account holds notes |
| `ICBaseAttachment` | `ICCloudSyncingObject` | synced model object |
| `ICAttachment` | `ICBaseAttachment` | family `IC*Attachment` |
| `ICAttachmentAudioModel` | `ICAttachmentModel` | family `ICAttachment*Model` |
| `ICAttachmentGalleryModel` | `ICAttachmentModel` | family `ICAttachment*Model` |
| `ICAttachmentPaperBundleModel` | `ICAttachmentModel` | family `ICAttachment*Model` |
| `ICAttachmentPreviewImage` | `NSManagedObject` | GUESS: stored model object |
| `ICAttachmentTableModel` | `ICAttachmentModel` | family `ICAttachment*Model` |
| `ICAttachmentsFilterTypeSelection` | `ICFilterTypeSelection` | family `IC*FilterTypeSelection` |
| `ICChecklistsFilterTypeSelection` | `ICFilterTypeSelection` | family `IC*FilterTypeSelection` |
| `ICDateFilterTypeSelection` | `ICFilterTypeSelection` | family `IC*FilterTypeSelection` |
| `ICDateCreatedFilterTypeSelection` | `ICDateFilterTypeSelection` | a kind of date filter |
| `ICDateEditedFilterTypeSelection` | `ICDateFilterTypeSelection` | a kind of date filter |
| `ICDeviceMigrationState` | `NSManagedObject` | GUESS: stored model object |
| `ICFolder` | `ICNoteContainer` | a folder holds notes |
| `ICFoldersFilterTypeSelection` | `ICFilterTypeSelection` | family `IC*FilterTypeSelection` |
| `ICHashtag` | `ICCloudSyncingObject` | synced model object |
| `ICInclusionFilterTypeSelection` | `ICFilterTypeSelection` | family `IC*FilterTypeSelection` |
| `ICInlineAttachment` | `ICBaseAttachment` | family `IC*Attachment` |
| `ICInvitation` | `ICCloudSyncingObject` | synced model object |
| `ICLegacyAttachmentFileWrapper` | `NSFileWrapper` | GUESS from `FileWrapper` |
| `ICLegacyTombstone` | `NSManagedObject` | GUESS: stored model object |
| `ICLockedNotesFilterTypeSelection` | `ICFilterTypeSelection` | family `IC*FilterTypeSelection` |
| `ICMedia` | `ICCloudSyncingObject` | synced model object |
| `ICMentionsFilterTypeSelection` | `ICFilterTypeSelection` | family `IC*FilterTypeSelection` |
| `ICNote` | `ICCloudSyncingObject` | synced model object |
| `ICNoteData` | `NSManagedObject` | GUESS: stored model object |
| `ICParticipantsFilterTypeSelection` | `ICFilterTypeSelection` | family `IC*FilterTypeSelection` |
| `ICPinnedNotesFilterTypeSelection` | `ICFilterTypeSelection` | family `IC*FilterTypeSelection` |
| `ICQuickNotesFilterTypeSelection` | `ICFilterTypeSelection` | family `IC*FilterTypeSelection` |
| `ICRemoteFileWrapper` | `NSFileWrapper` | GUESS from `FileWrapper` |
| `ICSearchQueryOperation` | `NSOperation` | GUESS from `Operation` |
| `ICSharedFilterTypeSelection` | `ICFilterTypeSelection` | family `IC*FilterTypeSelection` |
| `ICTTMutableParagraphStyle` | `ICTTParagraphStyle` | Foundation `Mutable` pattern |

Every other class derives from `NSObject`.

## Values we chose

The integers are `ICDateFilterRelativeRangeSelectionTypeValidCount` = 0, `ICFilterTypeCount` = 0, `ICFolderNameMaxLength` = 255. The folder name limit is not 0 so that folder names can be typed.

Each of these constants holds its own name (GUESS for `DeviceLocalAccountID`: that it is a constant and not a function):

- `DeviceLocalAccountID`
- `ICAccountDidChangePassphraseNotification`
- `ICAccountWillBeDeletedNotification`
- `ICAccountWillChangePassphraseNotification`
- `ICAccountsDidChangeNotification`
- `ICAttachmentDidLoadNotification`
- `ICAttachmentDidUpdateMarkupDataNotification`
- `ICAttachmentPreviewImagesDidUpdateNotification`
- `ICAttachmentUTTypeGallery`
- `ICAttachmentUTTypeInlineDrawing`
- `ICAttachmentUTTypeInlineDrawingV1`
- `ICAttachmentUTTypePaperDocumentPDF`
- `ICAttachmentUTTypePaperDocumentScan`
- `ICAttachmentUTTypeSystemPaper`
- `ICAttachmentUTTypeTable`
- `ICAttachmentWasDeletedNotification`
- `ICAttachmentWasUndeletedNotification`
- `ICAuthenticationStateDidAuthenticateNotification`
- `ICAuthenticationStateDidDeauthenticateNotification`
- `ICCloudContextHasPendingOperationsDidChangeNotification`
- `ICCloudRecordTypeAccountData`
- `ICCloudSyncingObjectRecordKeyCryptoIterationCount`
- `ICCloudSyncingObjectRecordKeyCryptoSalt`
- `ICNoteContextDidMergeChangesFromContextDidSaveNotification`
- `ICNoteDidPerformMergeNotification`
- `ICNotePasteboardUTI`
- `ICNoteWillBeDeletedNotification`
- `ICNoteWillBeUndeletedNotification`
- `ICNoteWillMoveFromRecentlyDeletedFolderNotification`
- `ICNoteWillMoveToRecentlyDeletedFolderNotification`
- `ICNotesAppURLScheme`
- `ICNotesCloudContextDidFetchShareNotification`
- `ICNotesCloudContextDidFetchShareNotificationAccountIDKey`
- `ICNotesCloudContextDidFetchShareNotificationShareKey`
- `ICNotesContextRefreshNotification`
- `ICSimulateQuotaExceededOnTrashRecoveryKey`
- `ICTTAttributeNameEmphasis`
- `ICTTAttributeNameFont`
- `ICTTAttributeNameFontHints`
- `ICTTAttributeNameForegroundColor`
- `ICTTAttributeNameGeneratedByWritingTools`
- `ICTTAttributeNameParagraphStyle`
- `ICTTAttributeNameReplicaID`
- `ICTTAttributeNameStrikethrough`
- `ICTTAttributeNameSuperscript`
- `ICTTAttributeNameTimestamp`
- `ICTTAttributeNameUnderline`
- `ICTTMergeableUndoStringDidAddUndoNotification`
- `ICTableAttachmentProviderDidMergeTable`
- `ICUserNotificationRegistrationCompleted`
- `kICAirDropDocumentExtension`
- `kICCloudNotificationsNotesPayloadInlineAttachmentUUIDKey`
- `kICCloudNotificationsNotesPayloadKey`
- `kICCloudNotificationsNotesPayloadNoteUUIDKey`
- `kICCurrentAccountKeyIdentifierV2`
- `kICNotificationNoteIdentifierKey`

## Swift names

Every name comes from Notes' import list. Signatures are read from the mangled names; nothing else is known. Labels of enum case values and the order of members are ours.

| Group | Behaviour |
|---|---|
| Value types with full initialisers or getters, `ICObjectReferences`, array, string, range, progress and URL helpers, `FileManager` conformance, Core Data save, fetch request and notification sequences, `NotificationSource`, loggers | inferred from the name and public API |
| Cloud, activity events, SharePlay, speech, transcription, query building, serialisation, identifier strings and URI type names | log once, then return `nil`, `false`, empty, or throw |
| `ICCloudSyncingObject.cloudSyncingObjectActivityEvent(forData:fallback:)` | the result is not optional: a blank object |
| `waitForConfigurationChange` | waits until cancelled unless the condition already holds |

GUESSES: `managedIdentifier` of an object is its Core Data object URI; `ICObjectReferences.Types` has one case per reference case (only `folder` is named); `searching` starts at the given index inclusive; `ic_fetchRequest` uses the entity's name.

`NSManagedObjectContext.didMergeChangesNotifications` never yields on Darling: its CoreData defines `NSManagedObjectContextDidMergeChangesObjectIDsNotification` but does not post it.

GUESSES: an account's `AccountID.Authority` is `synced` with the account's Core Data object URI (the names leave no other place for something that tells accounts apart, and nothing says which account is the local one, so code that looks for `local` never finds it), and its context type is `modern`; a temporary URI changes when the object is first saved. `ICQuery` decodes from the keys `entity` and `type` in Swift's synthesized enum format. `LoggingConfiguration` is `@frozen` (Notes imports its type metadata name) with an empty layout. `DispatchTimeInterval.timeInterval` gives `never` for NaN, infinity and values too large to hold, and 0 for those too far below zero.

`EditNoteActivity` conforms to `GroupActivity`, which the two `GroupSessionProvider` extensions require. `sharedGroupSessionProvider(for:share:container:)` throws. `personalGroupSessionProvider(for:)` returns a provider that waits for good (GUESS: its identifier is a new UUID).

### Values we chose

`ManagedEntityContextType` raw values `html`, `modern`; `CallerOrigin` texts "You", "Someone"; `FastSync.MessageVersion.current` 1; logger subsystem `com.apple.Notes` with the member name as category; `ICNotesVersionUnknown` and `ICCRMergeResultUnknown` = 0.

## Methods

Added from the list of methods that Notes was seen to call in a guest run. The names and the receiving classes come from that list; every argument and return type not spelled out by a name is a GUESS.

| Method | Behaviour |
|---|---|
| `startSharedContextWithOptions:`, `sharedContext` (`ICNoteContext`) | GUESS: the start makes one instance, `sharedContext` is `nil` before it; the options are ignored |
| `sharedState`, `sharedContext` (`ICCloudContext`) | GUESS: one instance, made on first use |
| `initializeDownloaderAfterDelayIfNecessary`, `setShareNotifierEnabled:`, `refreshBiometricsContext`, `refreshHasPasscode` | GUESS: do nothing |
| `ic_containsFaultingManagedObjects:` (`NSManagedObject`) | GUESS: `YES` if any object of the collection is a fault |
| `managedObjectContext`, `databaseOpenError`, `persistentContainer` (`ICNoteContext`) | GUESS: return `nil` while note storage is not wired |
| `workerManagedObjectContext` (`ICNoteContext`) | GUESS: an empty `NSPrivateQueueConcurrencyType` `NSManagedObjectContext` with no persistent store (unblocks background `perform` / `withCheckedContinuation` launch tasks without wiring note storage) |
| `setDeauthenticationTimerRunLoopModes:` (`ICAuthenticationState`) | GUESS: retains the modes object |
| `extendDeauthenticationTimer` (`ICAuthenticationState`) | GUESS: do nothing |
| `setCloudContextDelegate:` (`ICCloudContext`) | GUESS: unretained delegate setter |
| `hasSharedContext` (`ICNoteContext`) | returns `YES` after `startSharedContextWithOptions:` has created the shared context |
| `primaryICloudACAccount` (`ICNoteContext`), `temporaryAssetDirectoryURL` (`ICCloudSyncingObject`), `deviceMigrationStateWithDeviceIdentifier:context:` (`ICDeviceMigrationState`), `cloudKitAccountInContext:` (`ICAccount`) | GUESS: `nil` |
| `deviceMigrationStatesByAccountIDInContext:` (`ICDeviceMigrationState`), `allActiveAccountsInContext:`, `allActiveCloudKitAccountsInContext:` (`ICAccount`), `notesMatchingPredicate:context:` (`ICNote`), `attachmentsMatchingPredicate:context:` (`ICBaseAttachment`), `ic_objectsMatchingPredicate:context:`, `ic_objectIDsMatchingPredicate:context:`, `ic_objectIDsMatchingPredicate:sortDescriptors:context:` (`NSManagedObject`) | GUESS: empty dictionary or empty array (no note storage wired) |
| `isCloudKitAccountAvailable` (`ICAccount`), `fastSyncEnabled`, `requestUserNotificationAuthorizationAtLaunch` (`ICCloudConfiguration`), `hasAnySharedObjectInContext:` (`ICCloudSyncingObject`) | GUESS: `NO` |
| `predicateForVisibleObjects`, `predicateForUnmarkedForDeletionObjects` (`ICCloudSyncingObject`) | GUESS: `[NSPredicate predicateWithValue:YES]` |
| `predicateForPasswordProtectedObjects` (`ICCloudSyncingObject`), `predicateForAllPaperKitBackedAttachments` (`ICAttachment`) | GUESS: `[NSPredicate predicateWithValue:NO]` |
| `regenerateStandardizedContentForAllHashtagsInContext:hasChanges:` (`ICHashtag`) | GUESS: do nothing; `hasChanges` is not dereferenced because its argument type is not verified |
| `initWithManagedObjectContext:` (`ICParticipantUpdater`) | GUESS: retains the managed object context and releases it on `dealloc` |
| `updateWithCompletion:` (`ICParticipantUpdater`) | GUESS: do nothing, then call the completion block later with an error (DarlingStubFailCompletion) |
| `ic_save` (`NSManagedObjectContext`) | returns `YES` if `![self hasChanges]`, otherwise delegates to `[self save:&error]` |
| `launchTaskMaxRetries` (`ICCloudConfiguration`) | GUESS: `3` (positive retry budget for upgrade launch tasks) |
| `sharedScheduler` (`ICBackgroundTaskScheduler`), `sharedConfiguration` (`ICCloudConfiguration`) | GUESS: one instance, made on first use |
| `markOldTrashedNotesForDeletionInContext:` (`ICNoteContext`), `deletePreviewItemHardLinkURLsWithContext:` (`ICAttachmentModel`), `enumerate*` (`ICCloudSyncingObject`, `ICNote`, `ICAttachment`, `ICInlineAttachment`, `ICMedia`, `ICAttachmentPreviewImage`), `ic_enumerateObjectsMatchingPredicate:sortDescriptors:relationshipKeyPathsForPrefetching:context:batchSize:saveAfterBatch:usingBlock:` (`NSManagedObject`), `registerTask:` (`ICBackgroundTaskScheduler`), `registerStateHandler`, `syncWithReason:completionHandler:` (`ICCloudContext`), `loadSharedConfigurationWithCompletionHandler:` (`ICCloudConfiguration`), `fetchAndSetMigrationStateForAccountID:withCompletionHandler:`, `updateAllLegacyAccountMigrationStatesInContext:`, `deleteMigratedHTMLAccountsInContext:` (`ICMigrationUtilities`), `deletePasteboardDataFiles` (`ICDataPersister`) | GUESS: do nothing; enumeration and completion blocks are not invoked |
| `sharedController` (`ICCloudNotificationsController`) | GUESS: one instance, made on first use |
| `isAuthenticated`, `biometricsEnabledForAccount:` (`ICAuthenticationState`), `containsUnduplicatableNotes:` (`ICNote`), `shouldAuthenticateWithCustomPasswordForObject:` (`ICCryptoStrategyFactory`), `biometricsAvailable`, `biometricsEnrolled`, `biometricsLockedOut` (`ICLocalAuthentication`) | GUESS: `NO` |
| `defaultAccountInContext:`, `localAccountInContext:` (`ICAccount`), `noteWithUUID:context:`, `newEmptyNoteWithUUID:folder:` (`ICNote`), `accountToAddSmartFolderWithModernContext:`, `defaultAccountWithHTMLNoteContext:` (`ICDefaultAccountUtilities`), `legacyAccountForPrimaryICloudAccountWithContext:` (`ICLegacyAccountUtilities`) | GUESS: `nil` (no note storage wired) |
| `allActiveAccountsInContextSortedByAccountType:` (`ICAccount`) | GUESS: empty array (no note storage wired) |
| `isSubscribedToMentionNotificationsForAccount:` (`ICCloudNotificationsController`) | GUESS: `NO` |
| `predicateForAttachmentBrowserWithContext:` (`ICAttachment`) | GUESS: `[NSPredicate predicateWithValue:NO]` (no note storage wired) |
| `snapshotManagedObjectContext` (`ICNoteContext`) | GUESS: an empty `NSPrivateQueueConcurrencyType` `NSManagedObjectContext` with no persistent store (unblocks import/snapshot callers without wiring note storage) |
| `logProfilingWithMessage:` (`ICSearchProfiler`) | GUESS: do nothing |
| `newOperationQueueWithName:` (`ICSearchQueryOperation`) | GUESS: returns a newly allocated (+1) `NSOperationQueue` with `name` set when non-nil |
| `updateSubscriptionPreferenceForMentionNotifications:forAccount:` (`ICCloudNotificationsController`) | GUESS: do nothing |
