/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef NOTESSHAREDCLASSES_H
#define NOTESSHAREDCLASSES_H

#import <Foundation/Foundation.h>

@class NSManagedObjectContext;

__attribute__((visibility("default")))
@interface ICAccountProxy : NSObject
@end

__attribute__((visibility("default")))
@interface ICActivityStreamDigest : NSObject
@end

__attribute__((visibility("default")))
@interface ICAirDropDocument : NSObject
@end

__attribute__((visibility("default")))
@interface ICAppURLUtilities : NSObject
@end

__attribute__((visibility("default")))
@interface ICAppearanceInfo : NSObject
@end

__attribute__((visibility("default")))
@interface ICAttachmentModel : NSObject
+ (void)deletePreviewItemHardLinkURLsWithContext:(NSManagedObjectContext *)context;
@end

__attribute__((visibility("default")))
@interface ICAttachmentAudioModel : ICAttachmentModel
@end

__attribute__((visibility("default")))
@interface ICAttachmentGalleryModel : ICAttachmentModel
@end

__attribute__((visibility("default")))
@interface ICAttachmentPaperBundleModel : ICAttachmentModel
@end

__attribute__((visibility("default")))
@interface ICAttachmentPreviewImageCache : NSObject
@end

__attribute__((visibility("default")))
@interface ICAttachmentTableModel : ICAttachmentModel
@end

__attribute__((visibility("default")))
@interface ICFilterTypeSelection : NSObject
@end

__attribute__((visibility("default")))
@interface ICAttachmentsFilterTypeSelection : ICFilterTypeSelection
@end

__attribute__((visibility("default")))
@interface ICAuthenticationState : NSObject
+ (instancetype)sharedState;
- (void)setDeauthenticationTimerRunLoopModes:(id)modes;
- (void)extendDeauthenticationTimer;
- (BOOL)isAuthenticated;
- (BOOL)biometricsEnabledForAccount:(id)account;
@end

__attribute__((visibility("default")))
@interface ICAutoCompleteSuggestionsItem : NSObject
@end

__attribute__((visibility("default")))
@interface ICBackgroundTaskScheduler : NSObject
+ (instancetype)sharedScheduler;
- (void)registerTask:(id)task;
@end

__attribute__((visibility("default")))
@interface ICBackgroundTranscriptionHelper : NSObject
@end

__attribute__((visibility("default")))
@interface ICCKShareUnknownParticipant : NSObject
@end

__attribute__((visibility("default")))
@interface ICChecklistsFilterTypeSelection : ICFilterTypeSelection
@end

__attribute__((visibility("default")))
@interface ICCloudConfiguration : NSObject
+ (instancetype)sharedConfiguration;
+ (void)loadSharedConfigurationWithCompletionHandler:(id)completionHandler;
- (BOOL)fastSyncEnabled;
- (BOOL)requestUserNotificationAuthorizationAtLaunch;
- (NSUInteger)launchTaskMaxRetries;
@end

__attribute__((visibility("default")))
@interface ICCloudContext : NSObject
+ (instancetype)sharedContext;
+ (void)registerStateHandler;
// The delegate is not retained.
- (void)setCloudContextDelegate:(id)delegate;
- (void)syncWithReason:(NSString *)reason completionHandler:(id)completionHandler;
@end

__attribute__((visibility("default")))
@interface ICCloudNotificationsController : NSObject
+ (instancetype)sharedController;
- (BOOL)isSubscribedToMentionNotificationsForAccount:(id)account;
- (void)updateSubscriptionPreferenceForMentionNotifications:(BOOL)enabled forAccount:(id)account;
@end

__attribute__((visibility("default")))
@interface ICCloudThrottlingPolicy : NSObject
@end

__attribute__((visibility("default")))
@interface ICCompatibilityController : NSObject
@end

__attribute__((visibility("default")))
@interface ICCrossAppHashtagManager : NSObject
@end

__attribute__((visibility("default")))
@interface ICCryptoConvergenceController : NSObject
@end

__attribute__((visibility("default")))
@interface ICCryptoConvergenceControllerConfiguration : NSObject
@end

__attribute__((visibility("default")))
@interface ICCryptoStrategyFactory : NSObject
+ (BOOL)shouldAuthenticateWithCustomPasswordForObject:(id)object;
@end

__attribute__((visibility("default")))
@interface ICDataPersister : NSObject
+ (void)deletePasteboardDataFiles;
@end

__attribute__((visibility("default")))
@interface ICDatabaseStateHandler : NSObject
@end

__attribute__((visibility("default")))
@interface ICDateFilterTypeSelection : ICFilterTypeSelection
@end

__attribute__((visibility("default")))
@interface ICDateCreatedFilterTypeSelection : ICDateFilterTypeSelection
@end

__attribute__((visibility("default")))
@interface ICDateEditedFilterTypeSelection : ICDateFilterTypeSelection
@end

__attribute__((visibility("default")))
@interface ICDefaultAccountUtilities : NSObject
+ (id)accountToAddSmartFolderWithModernContext:(NSManagedObjectContext *)context;
+ (id)defaultAccountWithHTMLNoteContext:(NSManagedObjectContext *)context;
@end

__attribute__((visibility("default")))
@interface ICFilterSelection : NSObject
@end

__attribute__((visibility("default")))
@interface ICFoldersFilterTypeSelection : ICFilterTypeSelection
@end

__attribute__((visibility("default")))
@interface ICHandoffController : NSObject
@end

__attribute__((visibility("default")))
@interface ICHashtagController : NSObject
@end

__attribute__((visibility("default")))
@interface ICInclusionFilterTypeSelection : ICFilterTypeSelection
@end

__attribute__((visibility("default")))
@interface ICKeychain : NSObject
@end

__attribute__((visibility("default")))
@interface ICLegacyAccountUtilities : NSObject
+ (id)legacyAccountForPrimaryICloudAccountWithContext:(NSManagedObjectContext *)context;
@end

__attribute__((visibility("default")))
@interface ICLegacyAttachmentFileWrapper : NSFileWrapper
@end

__attribute__((visibility("default")))
@interface ICLegacyAttachmentUtilities : NSObject
@end

__attribute__((visibility("default")))
@interface ICLegacyContentUtilities : NSObject
@end

__attribute__((visibility("default")))
@interface ICLocalAuthentication : NSObject
+ (void)refreshBiometricsContext;
+ (void)refreshHasPasscode;
+ (BOOL)biometricsAvailable;
+ (BOOL)biometricsEnrolled;
+ (BOOL)biometricsLockedOut;
@end

__attribute__((visibility("default")))
@interface ICLockedNotesFilterTypeSelection : ICFilterTypeSelection
@end

__attribute__((visibility("default")))
@interface ICMentionsController : NSObject
@end

__attribute__((visibility("default")))
@interface ICMentionsFilterTypeSelection : ICFilterTypeSelection
@end

__attribute__((visibility("default")))
@interface ICMergeableDictionary : NSObject
@end

__attribute__((visibility("default")))
@interface ICMigrationUtilities : NSObject
+ (void)fetchAndSetMigrationStateForAccountID:(NSString *)accountID withCompletionHandler:(id)completionHandler;
+ (void)updateAllLegacyAccountMigrationStatesInContext:(NSManagedObjectContext *)context;
+ (void)deleteMigratedHTMLAccountsInContext:(NSManagedObjectContext *)context;
@end

__attribute__((visibility("default")))
@interface ICModernSearchIndexerDataSource : NSObject
@end

__attribute__((visibility("default")))
@interface ICNoteAllAccountVisibilityTesting : NSObject
@end

__attribute__((visibility("default")))
@interface ICNoteContext : NSObject
+ (instancetype)startSharedContextWithOptions:(NSUInteger)options;
// nil until started.
+ (instancetype)sharedContext;
+ (BOOL)hasSharedContext;
+ (void)markOldTrashedNotesForDeletionInContext:(NSManagedObjectContext *)context;
- (NSManagedObjectContext *)managedObjectContext;
- (NSManagedObjectContext *)workerManagedObjectContext;
- (NSManagedObjectContext *)snapshotManagedObjectContext;
- (id)persistentContainer;
- (NSError *)databaseOpenError;
- (id)primaryICloudACAccount;
@end

__attribute__((visibility("default")))
@interface ICNoteCryptoStrategyV2 : NSObject
@end

__attribute__((visibility("default")))
@interface ICNotePasteboardData : NSObject
@end

__attribute__((visibility("default")))
@interface ICOutlineState : NSObject
@end

__attribute__((visibility("default")))
@interface ICParticipantUpdater : NSObject
- (instancetype)initWithManagedObjectContext:(NSManagedObjectContext *)context;
- (void)updateWithCompletion:(id)completion;
@end

__attribute__((visibility("default")))
@interface ICParticipantsFilterTypeSelection : ICFilterTypeSelection
@end

__attribute__((visibility("default")))
@interface ICPinnedNotesFilterTypeSelection : ICFilterTypeSelection
@end

__attribute__((visibility("default")))
@interface ICQuickNotesFilterTypeSelection : ICFilterTypeSelection
@end

__attribute__((visibility("default")))
@interface ICRandomNumberGenerator : NSObject
@end

__attribute__((visibility("default")))
@interface ICRandomTextGenerator : NSObject
@end

__attribute__((visibility("default")))
@interface ICReindexer : NSObject
@end

__attribute__((visibility("default")))
@interface ICRemoteFileAttachmentDownloader : NSObject
+ (void)initializeDownloaderAfterDelayIfNecessary;
@end

__attribute__((visibility("default")))
@interface ICRemoteFileWrapper : NSFileWrapper
@end

__attribute__((visibility("default")))
@interface ICSearchProfiler : NSObject
+ (void)logProfilingWithMessage:(NSString *)message;
@end

__attribute__((visibility("default")))
@interface ICSearchQueryOperation : NSOperation
+ (NSOperationQueue *)newOperationQueueWithName:(NSString *)name;
@end

__attribute__((visibility("default")))
@interface ICSearchSuggestion : NSObject
@end

__attribute__((visibility("default")))
@interface ICSearchSuggestionsContext : NSObject
@end

__attribute__((visibility("default")))
@interface ICSearchToken : NSObject
@end

__attribute__((visibility("default")))
@interface ICShareNotifier : NSObject
+ (void)setShareNotifierEnabled:(BOOL)enabled;
@end

__attribute__((visibility("default")))
@interface ICSharedFilterTypeSelection : ICFilterTypeSelection
@end

__attribute__((visibility("default")))
@interface ICTTAttachment : NSObject
@end

__attribute__((visibility("default")))
@interface ICTTAudioRecording : NSObject
@end

__attribute__((visibility("default")))
@interface ICTTFont : NSObject
@end

__attribute__((visibility("default")))
@interface ICTTMergeableAttributedString : NSObject
@end

__attribute__((visibility("default")))
@interface ICTTParagraphStyle : NSObject
@end

__attribute__((visibility("default")))
@interface ICTTMutableParagraphStyle : ICTTParagraphStyle
@end

__attribute__((visibility("default")))
@interface ICTTTodo : NSObject
@end

__attribute__((visibility("default")))
@interface ICTableVersionedDocument : NSObject
@end

__attribute__((visibility("default")))
@interface ICTagSelection : NSObject
@end

__attribute__((visibility("default")))
@interface ICUTType : NSObject
@end

__attribute__((visibility("default")))
@interface NotesAssistantAccountManager : NSObject
@end

#endif
