// CFLAGS: -Isrc/private-frameworks/NotesShared/include -fno-objc-arc -Wall -Wextra -framework Foundation -F/System/Library/PrivateFrameworks -framework NotesShared -framework CoreData -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <NotesShared/NotesShared.h>
#include <stdio.h>

static int failures;

static void expect(BOOL ok, const char *what)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

@interface Fault : NSObject {
@public
	BOOL fault;
}
@end

@implementation Fault
- (BOOL)isFault
{
	return fault;
}
@end

static int trackedDeallocated;

@interface TrackedObject : NSObject
@end

@implementation TrackedObject
- (void)dealloc
{
	++trackedDeallocated;
	[super dealloc];
}
@end

static void checkMethods(void)
{
	expect([ICNoteContext sharedContext] == nil, "no context before the start");
	expect(![ICNoteContext hasSharedContext], "hasSharedContext false before start");
	ICNoteContext *context = [ICNoteContext startSharedContextWithOptions:0];
	expect(context != nil && [ICNoteContext startSharedContextWithOptions:1] == context, "start makes one context");
	expect([ICNoteContext sharedContext] == context, "shared note context");
	expect([ICNoteContext hasSharedContext], "hasSharedContext true after start");
	expect([context managedObjectContext] == nil, "no managed object context yet");
	expect([context workerManagedObjectContext] == nil, "no worker managed object context yet");
	expect([context databaseOpenError] == nil, "no database open error");
	expect([context primaryICloudACAccount] == nil, "no primary iCloud account");
	ICAuthenticationState *authState = [ICAuthenticationState sharedState];
	expect(authState != nil && authState == [ICAuthenticationState sharedState], "authentication state");
	NSArray *modes = [NSArray arrayWithObject:NSDefaultRunLoopMode];
	[authState setDeauthenticationTimerRunLoopModes:modes];
	expect([authState valueForKey:@"deauthenticationTimerRunLoopModes"] == modes, "run loop modes kept");
	[authState setDeauthenticationTimerRunLoopModes:nil];
	expect([authState valueForKey:@"deauthenticationTimerRunLoopModes"] == nil, "run loop modes cleared");

	trackedDeallocated = 0;
	ICAuthenticationState *ownedAuth = [[ICAuthenticationState alloc] init];
	TrackedObject *firstModes = [[TrackedObject alloc] init];
	TrackedObject *secondModes = [[TrackedObject alloc] init];
	[ownedAuth setDeauthenticationTimerRunLoopModes:firstModes];
	[firstModes release];
	expect(trackedDeallocated == 0, "run loop modes retained");
	[ownedAuth setDeauthenticationTimerRunLoopModes:firstModes];
	expect(trackedDeallocated == 0, "self-assignment keeps modes alive");
	[ownedAuth setDeauthenticationTimerRunLoopModes:secondModes];
	[secondModes release];
	expect(trackedDeallocated == 1, "replacing modes releases previous");
	[ownedAuth release];
	expect(trackedDeallocated == 2, "dealloc releases modes");

	ICCloudContext *cloud = [ICCloudContext sharedContext];
	expect(cloud != nil && cloud == [ICCloudContext sharedContext], "cloud context");
	id cloudDelegate = [[[NSObject alloc] init] autorelease];
	[cloud setCloudContextDelegate:cloudDelegate];
	expect([cloud valueForKey:@"cloudContextDelegate"] == cloudDelegate, "cloud context delegate kept");
	[cloud setCloudContextDelegate:nil];
	expect([cloud valueForKey:@"cloudContextDelegate"] == nil, "cloud context delegate cleared");
	[ICCloudContext registerStateHandler];
	[cloud syncWithReason:@"test" completionHandler:nil];
	ICBackgroundTaskScheduler *scheduler = [ICBackgroundTaskScheduler sharedScheduler];
	expect(scheduler != nil && scheduler == [ICBackgroundTaskScheduler sharedScheduler], "shared background task scheduler");
	trackedDeallocated = 0;
	TrackedObject *bgTask = [[TrackedObject alloc] init];
	[scheduler registerTask:bgTask];
	[scheduler registerTask:nil];
	[bgTask release];
	expect(trackedDeallocated == 1, "registerTask does not retain or leak task");
	ICCloudConfiguration *cloudConfig = [ICCloudConfiguration sharedConfiguration];
	expect(cloudConfig != nil && cloudConfig == [ICCloudConfiguration sharedConfiguration], "shared cloud configuration");
	expect(![cloudConfig fastSyncEnabled], "fast sync disabled");
	expect(![cloudConfig requestUserNotificationAuthorizationAtLaunch], "no notification prompt at launch");
	expect([cloudConfig launchTaskMaxRetries] == 3, "positive launch task retry limit");
	[ICCloudConfiguration loadSharedConfigurationWithCompletionHandler:nil];
	expect([ICCloudSyncingObject temporaryAssetDirectoryURL] == nil, "no temporary asset directory");
	expect([[ICAccount allActiveAccountsInContext:nil] isEqual:[NSArray array]], "no active accounts");
	expect(![ICAccount isCloudKitAccountAvailable], "no CloudKit account");
	expect([ICDeviceMigrationState deviceMigrationStateWithDeviceIdentifier:@"d" context:nil] == nil, "no device migration state");
	expect([[ICDeviceMigrationState deviceMigrationStatesByAccountIDInContext:nil] isEqual:[NSDictionary dictionary]], "no migration states by account");
	[ICMigrationUtilities fetchAndSetMigrationStateForAccountID:@"a" withCompletionHandler:nil];
	[ICMigrationUtilities updateAllLegacyAccountMigrationStatesInContext:nil];
	[ICMigrationUtilities deleteMigratedHTMLAccountsInContext:nil];
	[ICDataPersister deletePasteboardDataFiles];
	[ICRemoteFileAttachmentDownloader initializeDownloaderAfterDelayIfNecessary];
	[ICShareNotifier setShareNotifierEnabled:YES];
	[ICLocalAuthentication refreshBiometricsContext];
	[ICLocalAuthentication refreshHasPasscode];
	Fault *no = [[[Fault alloc] init] autorelease];
	Fault *yes = [[[Fault alloc] init] autorelease];
	yes->fault = YES;
	expect(![NSManagedObject ic_containsFaultingManagedObjects:[NSArray arrayWithObject:no]], "no faulting object");
	expect([NSManagedObject ic_containsFaultingManagedObjects:[NSSet setWithObjects:no, yes, nil]], "a faulting object");
}

int main(void)
{
	@autoreleasepool {
		expect([ICAccountDidChangePassphraseNotification isEqualToString:@"ICAccountDidChangePassphraseNotification"], "ICAccountDidChangePassphraseNotification");
		expect([ICAccountWillBeDeletedNotification isEqualToString:@"ICAccountWillBeDeletedNotification"], "ICAccountWillBeDeletedNotification");
		expect([ICAccountWillChangePassphraseNotification isEqualToString:@"ICAccountWillChangePassphraseNotification"], "ICAccountWillChangePassphraseNotification");
		expect([ICAccountsDidChangeNotification isEqualToString:@"ICAccountsDidChangeNotification"], "ICAccountsDidChangeNotification");
		expect([ICAttachmentDidLoadNotification isEqualToString:@"ICAttachmentDidLoadNotification"], "ICAttachmentDidLoadNotification");
		expect([ICAttachmentDidUpdateMarkupDataNotification isEqualToString:@"ICAttachmentDidUpdateMarkupDataNotification"], "ICAttachmentDidUpdateMarkupDataNotification");
		expect([ICAttachmentPreviewImagesDidUpdateNotification isEqualToString:@"ICAttachmentPreviewImagesDidUpdateNotification"], "ICAttachmentPreviewImagesDidUpdateNotification");
		expect([ICAttachmentUTTypeGallery isEqualToString:@"ICAttachmentUTTypeGallery"], "ICAttachmentUTTypeGallery");
		expect([ICAttachmentUTTypeInlineDrawing isEqualToString:@"ICAttachmentUTTypeInlineDrawing"], "ICAttachmentUTTypeInlineDrawing");
		expect([ICAttachmentUTTypeInlineDrawingV1 isEqualToString:@"ICAttachmentUTTypeInlineDrawingV1"], "ICAttachmentUTTypeInlineDrawingV1");
		expect([ICAttachmentUTTypePaperDocumentPDF isEqualToString:@"ICAttachmentUTTypePaperDocumentPDF"], "ICAttachmentUTTypePaperDocumentPDF");
		expect([ICAttachmentUTTypePaperDocumentScan isEqualToString:@"ICAttachmentUTTypePaperDocumentScan"], "ICAttachmentUTTypePaperDocumentScan");
		expect([ICAttachmentUTTypeSystemPaper isEqualToString:@"ICAttachmentUTTypeSystemPaper"], "ICAttachmentUTTypeSystemPaper");
		expect([ICAttachmentUTTypeTable isEqualToString:@"ICAttachmentUTTypeTable"], "ICAttachmentUTTypeTable");
		expect([ICAttachmentWasDeletedNotification isEqualToString:@"ICAttachmentWasDeletedNotification"], "ICAttachmentWasDeletedNotification");
		expect([ICAttachmentWasUndeletedNotification isEqualToString:@"ICAttachmentWasUndeletedNotification"], "ICAttachmentWasUndeletedNotification");
		expect([ICAuthenticationStateDidAuthenticateNotification isEqualToString:@"ICAuthenticationStateDidAuthenticateNotification"], "ICAuthenticationStateDidAuthenticateNotification");
		expect([ICAuthenticationStateDidDeauthenticateNotification isEqualToString:@"ICAuthenticationStateDidDeauthenticateNotification"], "ICAuthenticationStateDidDeauthenticateNotification");
		expect([ICCloudContextHasPendingOperationsDidChangeNotification isEqualToString:@"ICCloudContextHasPendingOperationsDidChangeNotification"], "ICCloudContextHasPendingOperationsDidChangeNotification");
		expect([ICCloudRecordTypeAccountData isEqualToString:@"ICCloudRecordTypeAccountData"], "ICCloudRecordTypeAccountData");
		expect([ICCloudSyncingObjectRecordKeyCryptoIterationCount isEqualToString:@"ICCloudSyncingObjectRecordKeyCryptoIterationCount"], "ICCloudSyncingObjectRecordKeyCryptoIterationCount");
		expect([ICCloudSyncingObjectRecordKeyCryptoSalt isEqualToString:@"ICCloudSyncingObjectRecordKeyCryptoSalt"], "ICCloudSyncingObjectRecordKeyCryptoSalt");
		expect([ICNoteContextDidMergeChangesFromContextDidSaveNotification isEqualToString:@"ICNoteContextDidMergeChangesFromContextDidSaveNotification"], "ICNoteContextDidMergeChangesFromContextDidSaveNotification");
		expect([ICNoteDidPerformMergeNotification isEqualToString:@"ICNoteDidPerformMergeNotification"], "ICNoteDidPerformMergeNotification");
		expect([ICNoteEntityName isEqualToString:@"ICNote"], "ICNoteEntityName");
		expect([ICNotePasteboardUTI isEqualToString:@"ICNotePasteboardUTI"], "ICNotePasteboardUTI");
		expect([ICNoteWillBeDeletedNotification isEqualToString:@"ICNoteWillBeDeletedNotification"], "ICNoteWillBeDeletedNotification");
		expect([ICNoteWillBeUndeletedNotification isEqualToString:@"ICNoteWillBeUndeletedNotification"], "ICNoteWillBeUndeletedNotification");
		expect([ICNoteWillMoveFromRecentlyDeletedFolderNotification isEqualToString:@"ICNoteWillMoveFromRecentlyDeletedFolderNotification"], "ICNoteWillMoveFromRecentlyDeletedFolderNotification");
		expect([ICNoteWillMoveToRecentlyDeletedFolderNotification isEqualToString:@"ICNoteWillMoveToRecentlyDeletedFolderNotification"], "ICNoteWillMoveToRecentlyDeletedFolderNotification");
		expect([ICNotesAppURLScheme isEqualToString:@"ICNotesAppURLScheme"], "ICNotesAppURLScheme");
		expect([ICNotesCloudContextDidFetchShareNotification isEqualToString:@"ICNotesCloudContextDidFetchShareNotification"], "ICNotesCloudContextDidFetchShareNotification");
		expect([ICNotesCloudContextDidFetchShareNotificationAccountIDKey isEqualToString:@"ICNotesCloudContextDidFetchShareNotificationAccountIDKey"], "ICNotesCloudContextDidFetchShareNotificationAccountIDKey");
		expect([ICNotesCloudContextDidFetchShareNotificationShareKey isEqualToString:@"ICNotesCloudContextDidFetchShareNotificationShareKey"], "ICNotesCloudContextDidFetchShareNotificationShareKey");
		expect([ICNotesContextRefreshNotification isEqualToString:@"ICNotesContextRefreshNotification"], "ICNotesContextRefreshNotification");
		expect([ICSimulateQuotaExceededOnTrashRecoveryKey isEqualToString:@"ICSimulateQuotaExceededOnTrashRecoveryKey"], "ICSimulateQuotaExceededOnTrashRecoveryKey");
		expect([ICTTAttributeNameEmphasis isEqualToString:@"ICTTAttributeNameEmphasis"], "ICTTAttributeNameEmphasis");
		expect([ICTTAttributeNameFont isEqualToString:@"ICTTAttributeNameFont"], "ICTTAttributeNameFont");
		expect([ICTTAttributeNameFontHints isEqualToString:@"ICTTAttributeNameFontHints"], "ICTTAttributeNameFontHints");
		expect([ICTTAttributeNameForegroundColor isEqualToString:@"ICTTAttributeNameForegroundColor"], "ICTTAttributeNameForegroundColor");
		expect([ICTTAttributeNameGeneratedByWritingTools isEqualToString:@"ICTTAttributeNameGeneratedByWritingTools"], "ICTTAttributeNameGeneratedByWritingTools");
		expect([ICTTAttributeNameParagraphStyle isEqualToString:@"ICTTAttributeNameParagraphStyle"], "ICTTAttributeNameParagraphStyle");
		expect([ICTTAttributeNameReplicaID isEqualToString:@"ICTTAttributeNameReplicaID"], "ICTTAttributeNameReplicaID");
		expect([ICTTAttributeNameStrikethrough isEqualToString:@"ICTTAttributeNameStrikethrough"], "ICTTAttributeNameStrikethrough");
		expect([ICTTAttributeNameSuperscript isEqualToString:@"ICTTAttributeNameSuperscript"], "ICTTAttributeNameSuperscript");
		expect([ICTTAttributeNameTimestamp isEqualToString:@"ICTTAttributeNameTimestamp"], "ICTTAttributeNameTimestamp");
		expect([ICTTAttributeNameUnderline isEqualToString:@"ICTTAttributeNameUnderline"], "ICTTAttributeNameUnderline");
		expect([ICTTMergeableUndoStringDidAddUndoNotification isEqualToString:@"ICTTMergeableUndoStringDidAddUndoNotification"], "ICTTMergeableUndoStringDidAddUndoNotification");
		expect([ICTTNSAttachmentAttributeName isEqualToString:@"NSAttachment"], "ICTTNSAttachmentAttributeName");
		expect([ICTTNSLinkAttributeName isEqualToString:@"NSLink"], "ICTTNSLinkAttributeName");
		expect([ICTTNSWritingDirectionAttributeName isEqualToString:@"NSWritingDirection"], "ICTTNSWritingDirectionAttributeName");
		expect([ICTableAttachmentProviderDidMergeTable isEqualToString:@"ICTableAttachmentProviderDidMergeTable"], "ICTableAttachmentProviderDidMergeTable");
		expect([ICUserNotificationRegistrationCompleted isEqualToString:@"ICUserNotificationRegistrationCompleted"], "ICUserNotificationRegistrationCompleted");
		expect([kICAirDropDocumentExtension isEqualToString:@"kICAirDropDocumentExtension"], "kICAirDropDocumentExtension");
		expect([kICCloudNotificationsNotesPayloadInlineAttachmentUUIDKey isEqualToString:@"kICCloudNotificationsNotesPayloadInlineAttachmentUUIDKey"], "kICCloudNotificationsNotesPayloadInlineAttachmentUUIDKey");
		expect([kICCloudNotificationsNotesPayloadKey isEqualToString:@"kICCloudNotificationsNotesPayloadKey"], "kICCloudNotificationsNotesPayloadKey");
		expect([kICCloudNotificationsNotesPayloadNoteUUIDKey isEqualToString:@"kICCloudNotificationsNotesPayloadNoteUUIDKey"], "kICCloudNotificationsNotesPayloadNoteUUIDKey");
		expect([kICCurrentAccountKeyIdentifierV2 isEqualToString:@"kICCurrentAccountKeyIdentifierV2"], "kICCurrentAccountKeyIdentifierV2");
		expect([kICNotificationNoteIdentifierKey isEqualToString:@"kICNotificationNoteIdentifierKey"], "kICNotificationNoteIdentifierKey");
		expect(ICDateFilterRelativeRangeSelectionTypeValidCount == 0, "ICDateFilterRelativeRangeSelectionTypeValidCount");
		expect(ICFilterTypeCount == 0, "ICFilterTypeCount");
		expect(ICFolderNameMaxLength == 255, "ICFolderNameMaxLength");
		expect([DeviceLocalAccountID isEqualToString:@"DeviceLocalAccountID"], "DeviceLocalAccountID");
		expect(ICCipherNameForCipherVersion() == NULL, "ICCipherNameForCipherVersion");
		expect(ICColorForEmphasisColorType() == NULL, "ICColorForEmphasisColorType");
		expect(ICEmphasisColorTypeForTag() == NULL, "ICEmphasisColorTypeForTag");
		expect(ICIsNotesURLScheme() == NULL, "ICIsNotesURLScheme");
		expect(ICNewLegacyContext() == NULL, "ICNewLegacyContext");
		expect(NSStringForEmphasisColorType() == NULL, "NSStringForEmphasisColorType");
		expect(NotesAppIsValidURL() == NULL, "NotesAppIsValidURL");
		expect(NotesAppPredicateForNoteMentionedInURL() == NULL, "NotesAppPredicateForNoteMentionedInURL");
		expect(NotesAppURLForNoteIdentifierOrTokenContentIdentifier() == NULL, "NotesAppURLForNoteIdentifierOrTokenContentIdentifier");
		expect(ic_currentEmphasisColorTypeDefault() == NULL, "ic_currentEmphasisColorTypeDefault");
		expect([ICCloudSyncingObject superclass] == [NSManagedObject class], "ICCloudSyncingObject superclass");
		expect([ICNoteContainer superclass] == [ICCloudSyncingObject class], "ICNoteContainer superclass");
		expect([ICAccount superclass] == [ICNoteContainer class], "ICAccount superclass");
		expect([ICAccountProxy superclass] == [NSObject class], "ICAccountProxy superclass");
		expect([ICActivityStreamDigest superclass] == [NSObject class], "ICActivityStreamDigest superclass");
		expect([ICAirDropDocument superclass] == [NSObject class], "ICAirDropDocument superclass");
		expect([ICAppURLUtilities superclass] == [NSObject class], "ICAppURLUtilities superclass");
		expect([ICAppearanceInfo superclass] == [NSObject class], "ICAppearanceInfo superclass");
		expect([ICBaseAttachment superclass] == [ICCloudSyncingObject class], "ICBaseAttachment superclass");
		expect([ICAttachment superclass] == [ICBaseAttachment class], "ICAttachment superclass");
		expect([ICAttachmentModel superclass] == [NSObject class], "ICAttachmentModel superclass");
		expect([ICAttachmentAudioModel superclass] == [ICAttachmentModel class], "ICAttachmentAudioModel superclass");
		expect([ICAttachmentGalleryModel superclass] == [ICAttachmentModel class], "ICAttachmentGalleryModel superclass");
		expect([ICAttachmentPaperBundleModel superclass] == [ICAttachmentModel class], "ICAttachmentPaperBundleModel superclass");
		expect([ICAttachmentPreviewImage superclass] == [NSManagedObject class], "ICAttachmentPreviewImage superclass");
		expect([ICAttachmentPreviewImageCache superclass] == [NSObject class], "ICAttachmentPreviewImageCache superclass");
		expect([ICAttachmentTableModel superclass] == [ICAttachmentModel class], "ICAttachmentTableModel superclass");
		expect([ICFilterTypeSelection superclass] == [NSObject class], "ICFilterTypeSelection superclass");
		expect([ICAttachmentsFilterTypeSelection superclass] == [ICFilterTypeSelection class], "ICAttachmentsFilterTypeSelection superclass");
		expect([ICAuthenticationState superclass] == [NSObject class], "ICAuthenticationState superclass");
		expect([ICAutoCompleteSuggestionsItem superclass] == [NSObject class], "ICAutoCompleteSuggestionsItem superclass");
		expect([ICBackgroundTaskScheduler superclass] == [NSObject class], "ICBackgroundTaskScheduler superclass");
		expect([ICBackgroundTranscriptionHelper superclass] == [NSObject class], "ICBackgroundTranscriptionHelper superclass");
		expect([ICCKShareUnknownParticipant superclass] == [NSObject class], "ICCKShareUnknownParticipant superclass");
		expect([ICChecklistsFilterTypeSelection superclass] == [ICFilterTypeSelection class], "ICChecklistsFilterTypeSelection superclass");
		expect([ICCloudConfiguration superclass] == [NSObject class], "ICCloudConfiguration superclass");
		expect([ICCloudContext superclass] == [NSObject class], "ICCloudContext superclass");
		expect([ICCloudNotificationsController superclass] == [NSObject class], "ICCloudNotificationsController superclass");
		expect([ICCloudThrottlingPolicy superclass] == [NSObject class], "ICCloudThrottlingPolicy superclass");
		expect([ICCompatibilityController superclass] == [NSObject class], "ICCompatibilityController superclass");
		expect([ICCrossAppHashtagManager superclass] == [NSObject class], "ICCrossAppHashtagManager superclass");
		expect([ICCryptoConvergenceController superclass] == [NSObject class], "ICCryptoConvergenceController superclass");
		expect([ICCryptoConvergenceControllerConfiguration superclass] == [NSObject class], "ICCryptoConvergenceControllerConfiguration superclass");
		expect([ICCryptoStrategyFactory superclass] == [NSObject class], "ICCryptoStrategyFactory superclass");
		expect([ICDataPersister superclass] == [NSObject class], "ICDataPersister superclass");
		expect([ICDatabaseStateHandler superclass] == [NSObject class], "ICDatabaseStateHandler superclass");
		expect([ICDateFilterTypeSelection superclass] == [ICFilterTypeSelection class], "ICDateFilterTypeSelection superclass");
		expect([ICDateCreatedFilterTypeSelection superclass] == [ICDateFilterTypeSelection class], "ICDateCreatedFilterTypeSelection superclass");
		expect([ICDateEditedFilterTypeSelection superclass] == [ICDateFilterTypeSelection class], "ICDateEditedFilterTypeSelection superclass");
		expect([ICDefaultAccountUtilities superclass] == [NSObject class], "ICDefaultAccountUtilities superclass");
		expect([ICDeviceMigrationState superclass] == [NSManagedObject class], "ICDeviceMigrationState superclass");
		expect([ICFilterSelection superclass] == [NSObject class], "ICFilterSelection superclass");
		expect([ICFolder superclass] == [ICNoteContainer class], "ICFolder superclass");
		expect([ICFoldersFilterTypeSelection superclass] == [ICFilterTypeSelection class], "ICFoldersFilterTypeSelection superclass");
		expect([ICHandoffController superclass] == [NSObject class], "ICHandoffController superclass");
		expect([ICHashtag superclass] == [ICCloudSyncingObject class], "ICHashtag superclass");
		expect([ICHashtagController superclass] == [NSObject class], "ICHashtagController superclass");
		expect([ICInclusionFilterTypeSelection superclass] == [ICFilterTypeSelection class], "ICInclusionFilterTypeSelection superclass");
		expect([ICInlineAttachment superclass] == [ICBaseAttachment class], "ICInlineAttachment superclass");
		expect([ICInvitation superclass] == [ICCloudSyncingObject class], "ICInvitation superclass");
		expect([ICKeychain superclass] == [NSObject class], "ICKeychain superclass");
		expect([ICLegacyAccountUtilities superclass] == [NSObject class], "ICLegacyAccountUtilities superclass");
		expect([ICLegacyAttachmentFileWrapper superclass] == [NSFileWrapper class], "ICLegacyAttachmentFileWrapper superclass");
		expect([ICLegacyAttachmentUtilities superclass] == [NSObject class], "ICLegacyAttachmentUtilities superclass");
		expect([ICLegacyContentUtilities superclass] == [NSObject class], "ICLegacyContentUtilities superclass");
		expect([ICLegacyTombstone superclass] == [NSManagedObject class], "ICLegacyTombstone superclass");
		expect([ICLocalAuthentication superclass] == [NSObject class], "ICLocalAuthentication superclass");
		expect([ICLockedNotesFilterTypeSelection superclass] == [ICFilterTypeSelection class], "ICLockedNotesFilterTypeSelection superclass");
		expect([ICMedia superclass] == [ICCloudSyncingObject class], "ICMedia superclass");
		expect([ICMentionsController superclass] == [NSObject class], "ICMentionsController superclass");
		expect([ICMentionsFilterTypeSelection superclass] == [ICFilterTypeSelection class], "ICMentionsFilterTypeSelection superclass");
		expect([ICMergeableDictionary superclass] == [NSObject class], "ICMergeableDictionary superclass");
		expect([ICMigrationUtilities superclass] == [NSObject class], "ICMigrationUtilities superclass");
		expect([ICModernSearchIndexerDataSource superclass] == [NSObject class], "ICModernSearchIndexerDataSource superclass");
		expect([ICNote superclass] == [ICCloudSyncingObject class], "ICNote superclass");
		expect([ICNoteAllAccountVisibilityTesting superclass] == [NSObject class], "ICNoteAllAccountVisibilityTesting superclass");
		expect([ICNoteContext superclass] == [NSObject class], "ICNoteContext superclass");
		expect([ICNoteCryptoStrategyV2 superclass] == [NSObject class], "ICNoteCryptoStrategyV2 superclass");
		expect([ICNoteData superclass] == [NSManagedObject class], "ICNoteData superclass");
		expect([ICNotePasteboardData superclass] == [NSObject class], "ICNotePasteboardData superclass");
		expect([ICOutlineState superclass] == [NSObject class], "ICOutlineState superclass");
		expect([ICParticipantUpdater superclass] == [NSObject class], "ICParticipantUpdater superclass");
		expect([ICParticipantsFilterTypeSelection superclass] == [ICFilterTypeSelection class], "ICParticipantsFilterTypeSelection superclass");
		expect([ICPinnedNotesFilterTypeSelection superclass] == [ICFilterTypeSelection class], "ICPinnedNotesFilterTypeSelection superclass");
		expect([ICQuickNotesFilterTypeSelection superclass] == [ICFilterTypeSelection class], "ICQuickNotesFilterTypeSelection superclass");
		expect([ICRandomNumberGenerator superclass] == [NSObject class], "ICRandomNumberGenerator superclass");
		expect([ICRandomTextGenerator superclass] == [NSObject class], "ICRandomTextGenerator superclass");
		expect([ICReindexer superclass] == [NSObject class], "ICReindexer superclass");
		expect([ICRemoteFileAttachmentDownloader superclass] == [NSObject class], "ICRemoteFileAttachmentDownloader superclass");
		expect([ICRemoteFileWrapper superclass] == [NSFileWrapper class], "ICRemoteFileWrapper superclass");
		expect([ICSearchProfiler superclass] == [NSObject class], "ICSearchProfiler superclass");
		expect([ICSearchQueryOperation superclass] == [NSOperation class], "ICSearchQueryOperation superclass");
		expect([ICSearchSuggestion superclass] == [NSObject class], "ICSearchSuggestion superclass");
		expect([ICSearchSuggestionsContext superclass] == [NSObject class], "ICSearchSuggestionsContext superclass");
		expect([ICSearchToken superclass] == [NSObject class], "ICSearchToken superclass");
		expect([ICShareNotifier superclass] == [NSObject class], "ICShareNotifier superclass");
		expect([ICSharedFilterTypeSelection superclass] == [ICFilterTypeSelection class], "ICSharedFilterTypeSelection superclass");
		expect([ICTTAttachment superclass] == [NSObject class], "ICTTAttachment superclass");
		expect([ICTTAudioRecording superclass] == [NSObject class], "ICTTAudioRecording superclass");
		expect([ICTTFont superclass] == [NSObject class], "ICTTFont superclass");
		expect([ICTTMergeableAttributedString superclass] == [NSObject class], "ICTTMergeableAttributedString superclass");
		expect([ICTTParagraphStyle superclass] == [NSObject class], "ICTTParagraphStyle superclass");
		expect([ICTTMutableParagraphStyle superclass] == [ICTTParagraphStyle class], "ICTTMutableParagraphStyle superclass");
		expect([ICTTTodo superclass] == [NSObject class], "ICTTTodo superclass");
		expect([ICTableVersionedDocument superclass] == [NSObject class], "ICTableVersionedDocument superclass");
		expect([ICTagSelection superclass] == [NSObject class], "ICTagSelection superclass");
		expect([ICUTType superclass] == [NSObject class], "ICUTType superclass");
		expect([NotesAssistantAccountManager superclass] == [NSObject class], "NotesAssistantAccountManager superclass");
		checkMethods();
	}
	return failures ? 1 : 0;
}
