/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesShared/NotesSharedClasses.h>
#import <NotesShared/NotesSharedSwiftTypes.h>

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

- (void)dealloc
{
	[_deauthenticationTimerRunLoopModes release];
	[super dealloc];
}
@end

@implementation ICAutoCompleteSuggestionsItem
@end

@implementation ICBackgroundTaskScheduler
@end

@implementation ICBackgroundTranscriptionHelper
@end

@implementation ICCKShareUnknownParticipant
@end

@implementation ICChecklistsFilterTypeSelection
@end

@implementation ICCloudConfiguration
@end

@implementation ICCloudContext {
	id _cloudContextDelegate;
}
IC_SHARED(sharedContext)

- (void)setCloudContextDelegate:(id)delegate
{
	_cloudContextDelegate = delegate;
}
@end

@implementation ICCloudNotificationsController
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
@end

@implementation ICDataPersister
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
@end

@implementation ICModernSearchIndexerDataSource
@end

@implementation ICNoteAllAccountVisibilityTesting
@end

@implementation ICNoteContext
static void *sharedNoteContext;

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

- (NSManagedObjectContext *)managedObjectContext
{
	return nil;
}

- (NSManagedObjectContext *)workerManagedObjectContext
{
	return nil;
}

- (NSError *)databaseOpenError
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

@implementation ICParticipantUpdater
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
@end

@implementation ICSearchQueryOperation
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
