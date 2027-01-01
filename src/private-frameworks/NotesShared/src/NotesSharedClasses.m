/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CoreData/CoreData.h>
#import <NotesShared/NotesSharedClasses.h>
#import <NotesShared/NotesSharedSwiftTypes.h>
#import <darling-stub-completion.h>

#define IC_SHARED(name) \
	+(instancetype)name \
	{ \
		static id instance; \
		static dispatch_once_t once; \
		dispatch_once(&once, ^{ instance = [[self alloc] init]; }); \
		return instance; \
	}

@implementation ICCloudSyncingObjectActivityEvent
@end

@implementation ICAccountProxy
@end

@implementation ICActivityStreamDigest
@end

@implementation ICAirDropDocument
@end

@implementation ICAppURLUtilities
@end

@implementation ICAppearanceInfo
@end

@implementation ICAttachmentModel
+ (void)deletePreviewItemHardLinkURLsWithContext:(NSManagedObjectContext *)context
{
	(void)context;
}
@end

@implementation ICAttachmentAudioModel
@end

@implementation ICAttachmentGalleryModel
@end

@implementation ICAttachmentPaperBundleModel
@end

@implementation ICAttachmentPreviewImageCache
@end

@implementation ICAttachmentTableModel
@end

@implementation ICFilterTypeSelection
@end

@implementation ICAttachmentsFilterTypeSelection
@end

@implementation ICAuthenticationState {
	id _deauthenticationTimerRunLoopModes;
}
IC_SHARED(sharedState)

- (void)setDeauthenticationTimerRunLoopModes:(id)modes
{
	id previous = _deauthenticationTimerRunLoopModes;
	_deauthenticationTimerRunLoopModes = [modes retain];
	[previous release];
}

- (void)extendDeauthenticationTimer
{
}

- (BOOL)isAuthenticated
{
	return NO;
}

- (BOOL)biometricsEnabledForAccount:(id)account
{
	(void)account;
	return NO;
}

- (void)dealloc
{
	[_deauthenticationTimerRunLoopModes release];
	[super dealloc];
}
@end

@implementation ICAutoCompleteSuggestionsItem
@end

@implementation ICBackgroundTaskScheduler
IC_SHARED(sharedScheduler)

- (void)registerTask:(id)task
{
	(void)task;
}
@end

@implementation ICBackgroundTranscriptionHelper
@end

@implementation ICCKShareUnknownParticipant
@end

@implementation ICChecklistsFilterTypeSelection
@end

@implementation ICCloudConfiguration
IC_SHARED(sharedConfiguration)

+ (void)loadSharedConfigurationWithCompletionHandler:(id)completionHandler
{
	DarlingStubFailCompletion(completionHandler);
}

- (BOOL)fastSyncEnabled
{
	return NO;
}

- (BOOL)requestUserNotificationAuthorizationAtLaunch
{
	return NO;
}

- (NSUInteger)launchTaskMaxRetries
{
	return 3;
}
@end

@implementation ICCloudContext {
	id _cloudContextDelegate;
}
IC_SHARED(sharedContext)

+ (void)registerStateHandler
{
}

- (void)setCloudContextDelegate:(id)delegate
{
	_cloudContextDelegate = delegate;
}

- (void)syncWithReason:(NSString *)reason completionHandler:(id)completionHandler
{
	(void)reason;
	DarlingStubFailCompletion(completionHandler);
}
@end

@implementation ICCloudNotificationsController
IC_SHARED(sharedController)

- (BOOL)isSubscribedToMentionNotificationsForAccount:(id)account
{
	(void)account;
	return NO;
}

- (void)updateSubscriptionPreferenceForMentionNotifications:(BOOL)enabled forAccount:(id)account
{
	(void)enabled;
	(void)account;
}
@end

@implementation ICCloudThrottlingPolicy
@end

@implementation ICCompatibilityController
@end

@implementation ICCrossAppHashtagManager
@end

@implementation ICCryptoConvergenceController
@end

@implementation ICCryptoConvergenceControllerConfiguration
@end

@implementation ICCryptoStrategyFactory
+ (BOOL)shouldAuthenticateWithCustomPasswordForObject:(id)object
{
	(void)object;
	return NO;
}
@end

@implementation ICDataPersister
+ (void)deletePasteboardDataFiles
{
}
@end

@implementation ICDatabaseStateHandler
@end

@implementation ICDateFilterTypeSelection
@end

@implementation ICDateCreatedFilterTypeSelection
@end

@implementation ICDateEditedFilterTypeSelection
@end

@implementation ICDefaultAccountUtilities
+ (id)accountToAddSmartFolderWithModernContext:(NSManagedObjectContext *)context
{
	(void)context;
	return nil;
}

+ (id)defaultAccountWithHTMLNoteContext:(NSManagedObjectContext *)context
{
	(void)context;
	return nil;
}
@end

@implementation ICFilterSelection
@end

@implementation ICFoldersFilterTypeSelection
@end

@implementation ICHandoffController
@end

@implementation ICHashtagController
@end

@implementation ICInclusionFilterTypeSelection
@end

@implementation ICKeychain
@end

@implementation ICLegacyAccountUtilities
+ (id)legacyAccountForPrimaryICloudAccountWithContext:(NSManagedObjectContext *)context
{
	(void)context;
	return nil;
}
@end

@implementation ICLegacyAttachmentFileWrapper
@end

@implementation ICLegacyAttachmentUtilities
@end

@implementation ICLegacyContentUtilities
@end

@implementation ICLocalAuthentication
+ (void)refreshBiometricsContext
{
}

+ (void)refreshHasPasscode
{
}

+ (BOOL)biometricsAvailable
{
	return NO;
}

+ (BOOL)biometricsEnrolled
{
	return NO;
}

+ (BOOL)biometricsLockedOut
{
	return NO;
}
@end

@implementation ICLockedNotesFilterTypeSelection
@end

@implementation ICMentionsController
@end

@implementation ICMentionsFilterTypeSelection
@end

@implementation ICMergeableDictionary
@end

@implementation ICMigrationUtilities
+ (void)fetchAndSetMigrationStateForAccountID:(NSString *)accountID withCompletionHandler:(id)completionHandler
{
	(void)accountID;
	DarlingStubFailCompletion(completionHandler);
}

+ (void)updateAllLegacyAccountMigrationStatesInContext:(NSManagedObjectContext *)context
{
	(void)context;
}

+ (void)deleteMigratedHTMLAccountsInContext:(NSManagedObjectContext *)context
{
	(void)context;
}
@end

@implementation ICModernSearchIndexerDataSource
@end

@implementation ICNoteAllAccountVisibilityTesting
@end

@implementation ICNoteContext {
	NSManagedObjectContext *_workerManagedObjectContext;
	NSManagedObjectContext *_snapshotManagedObjectContext;
}
static void *sharedNoteContext;

- (instancetype)init
{
	if ((self = [super init])) {
		_workerManagedObjectContext = [[NSManagedObjectContext alloc] initWithConcurrencyType:NSPrivateQueueConcurrencyType];
		_snapshotManagedObjectContext = [[NSManagedObjectContext alloc] initWithConcurrencyType:NSPrivateQueueConcurrencyType];
	}
	return self;
}

- (void)dealloc
{
	[_workerManagedObjectContext release];
	[_snapshotManagedObjectContext release];
	[super dealloc];
}

+ (instancetype)startSharedContextWithOptions:(NSUInteger)options
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		__atomic_store_n(&sharedNoteContext, (void *)[[self alloc] init], __ATOMIC_RELEASE);
	});
	return (ICNoteContext *)__atomic_load_n(&sharedNoteContext, __ATOMIC_ACQUIRE);
}

+ (instancetype)sharedContext
{
	return (ICNoteContext *)__atomic_load_n(&sharedNoteContext, __ATOMIC_ACQUIRE);
}

+ (BOOL)hasSharedContext
{
	return [self sharedContext] != nil;
}

+ (void)markOldTrashedNotesForDeletionInContext:(NSManagedObjectContext *)context
{
	(void)context;
}

- (NSManagedObjectContext *)managedObjectContext
{
	return nil;
}

- (NSManagedObjectContext *)workerManagedObjectContext
{
	return _workerManagedObjectContext;
}

- (NSManagedObjectContext *)snapshotManagedObjectContext
{
	return _snapshotManagedObjectContext;
}

- (id)persistentContainer
{
	return nil;
}

- (NSError *)databaseOpenError
{
	return nil;
}

- (id)primaryICloudACAccount
{
	return nil;
}
@end

@implementation ICNoteCryptoStrategyV2
@end

@implementation ICNotePasteboardData
@end

@implementation ICOutlineState
@end

@implementation ICParticipantUpdater {
	NSManagedObjectContext *_managedObjectContext;
}

- (instancetype)initWithManagedObjectContext:(NSManagedObjectContext *)context
{
	if ((self = [super init]))
		_managedObjectContext = [context retain];
	return self;
}

- (void)updateWithCompletion:(id)completion
{
	DarlingStubFailCompletion(completion);
}

- (void)dealloc
{
	[_managedObjectContext release];
	[super dealloc];
}
@end

@implementation ICParticipantsFilterTypeSelection
@end

@implementation ICPinnedNotesFilterTypeSelection
@end

@implementation ICQuickNotesFilterTypeSelection
@end

@implementation ICRandomNumberGenerator
@end

@implementation ICRandomTextGenerator
@end

@implementation ICReindexer
@end

@implementation ICRemoteFileAttachmentDownloader
+ (void)initializeDownloaderAfterDelayIfNecessary
{
}
@end

@implementation ICRemoteFileWrapper
@end

@implementation ICSearchProfiler
+ (void)logProfilingWithMessage:(NSString *)message
{
	(void)message;
}
@end

@implementation ICSearchQueryOperation
+ (NSOperationQueue *)newOperationQueueWithName:(NSString *)name
{
	NSOperationQueue *queue = [[NSOperationQueue alloc] init];
	if (name != nil)
		[queue setName:name];
	return queue;
}
@end

@implementation ICSearchSuggestion
@end

@implementation ICSearchSuggestionsContext
@end

@implementation ICSearchToken
@end

@implementation ICShareNotifier
+ (void)setShareNotifierEnabled:(BOOL)enabled
{
}
@end

@implementation ICSharedFilterTypeSelection
@end

@implementation ICTTAttachment
@end

@implementation ICTTAudioRecording
@end

@implementation ICTTFont
@end

@implementation ICTTMergeableAttributedString
@end

@implementation ICTTParagraphStyle
@end

@implementation ICTTMutableParagraphStyle
@end

@implementation ICTTTodo
@end

@implementation ICTableVersionedDocument
@end

@implementation ICTagSelection
@end

@implementation ICUTType
@end

@implementation NotesAssistantAccountManager
@end
