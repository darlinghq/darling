// CFLAGS: -Isrc/private-frameworks/NotesShared/include -fno-objc-arc -fblocks -Wall -Wextra -framework Foundation -F/System/Library/PrivateFrameworks -framework NotesShared -framework CoreData -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <NotesShared/NotesShared.h>
#include <stdio.h>
#include <unistd.h>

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
	NSManagedObjectContext *workerCtx = [context workerManagedObjectContext];
	expect(workerCtx != nil && [workerCtx isKindOfClass:[NSManagedObjectContext class]]
	    && [workerCtx concurrencyType] == NSPrivateQueueConcurrencyType
	    && [workerCtx persistentStoreCoordinator] == nil
	    && workerCtx == [context workerManagedObjectContext], "empty private-queue worker managed object context");
	__block BOOL ranOnWorker = NO;
	[workerCtx performBlockAndWait:^{
		ranOnWorker = YES;
	}];
	expect(ranOnWorker, "worker context executes performBlockAndWait:");
	NSManagedObjectContext *snapshotCtx = [context snapshotManagedObjectContext];
	expect(snapshotCtx != nil && [snapshotCtx isKindOfClass:[NSManagedObjectContext class]]
	    && [snapshotCtx concurrencyType] == NSPrivateQueueConcurrencyType
	    && [snapshotCtx persistentStoreCoordinator] == nil
	    && snapshotCtx != workerCtx
	    && snapshotCtx == [context snapshotManagedObjectContext], "empty private-queue snapshot managed object context");
	__block BOOL ranOnSnapshot = NO;
	[snapshotCtx performBlockAndWait:^{
		ranOnSnapshot = YES;
	}];
	expect(ranOnSnapshot, "snapshot context executes performBlockAndWait:");
	ICNoteContext *standaloneNoteCtx = [[ICNoteContext alloc] init];
	expect([standaloneNoteCtx workerManagedObjectContext] != nil && [standaloneNoteCtx workerManagedObjectContext] != workerCtx, "standalone note context has its own worker context");
	expect([standaloneNoteCtx snapshotManagedObjectContext] != nil && [standaloneNoteCtx snapshotManagedObjectContext] != snapshotCtx, "standalone note context has its own snapshot context");
	[standaloneNoteCtx release];
	__block int willSaveCount = 0;
	id willSaveObs = [[NSNotificationCenter defaultCenter] addObserverForName:NSManagedObjectContextWillSaveNotification
	    object:workerCtx queue:nil usingBlock:^(NSNotification *note) {
		(void)note;
		++willSaveCount;
	}];
	expect([workerCtx ic_save] && willSaveCount == 0, "ic_save returns YES without saving when context has no changes");
	[[NSNotificationCenter defaultCenter] removeObserver:willSaveObs];
	NSEntityDescription *saveEntity = [[[NSEntityDescription alloc] init] autorelease];
	[saveEntity setName:@"ICSaveTestEntity"];
	[saveEntity setManagedObjectClassName:@"NSManagedObject"];
	NSManagedObjectModel *saveModel = [[[NSManagedObjectModel alloc] init] autorelease];
	[saveModel setEntities:[NSArray arrayWithObject:saveEntity]];
	NSPersistentStoreCoordinator *saveCoord = [[[NSPersistentStoreCoordinator alloc] initWithManagedObjectModel:saveModel] autorelease];
	expect([saveCoord addPersistentStoreWithType:NSInMemoryStoreType configuration:nil URL:nil options:nil error:NULL] != nil, "in-memory store for ic_save test");
	NSManagedObjectContext *backedCtx = [[[NSManagedObjectContext alloc] initWithConcurrencyType:NSMainQueueConcurrencyType] autorelease];
	[backedCtx setPersistentStoreCoordinator:saveCoord];
	NSManagedObject *insertedBacked = [[[NSManagedObject alloc] initWithEntity:saveEntity insertIntoManagedObjectContext:backedCtx] autorelease];
	expect(insertedBacked != nil && [backedCtx hasChanges], "backed context has pending insert");
	expect([backedCtx ic_save] && ![backedCtx hasChanges], "ic_save commits dirty backed context and clears hasChanges");
	NSManagedObjectContext *unbackedCtx = [[[NSManagedObjectContext alloc] initWithConcurrencyType:NSMainQueueConcurrencyType] autorelease];
	NSManagedObject *insertedUnbacked = [[[NSManagedObject alloc] initWithEntity:saveEntity insertIntoManagedObjectContext:unbackedCtx] autorelease];
	expect(insertedUnbacked != nil && [unbackedCtx hasChanges], "unbacked context has pending insert");
	expect(![unbackedCtx ic_save], "ic_save returns NO for dirty context without store");
	expect([context persistentContainer] == nil, "no persistent container");
	expect([context databaseOpenError] == nil, "no database open error");
	expect([context primaryICloudACAccount] == nil, "no primary iCloud account");
	[ICNoteContext markOldTrashedNotesForDeletionInContext:workerCtx];
	ICAuthenticationState *authState = [ICAuthenticationState sharedState];
	expect(authState != nil && authState == [ICAuthenticationState sharedState], "authentication state");
	[authState extendDeauthenticationTimer];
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
	expect(![ICCloudSyncingObject hasAnySharedObjectInContext:workerCtx], "no shared objects");
	NSPredicate *visiblePred = [ICCloudSyncingObject predicateForVisibleObjects];
	NSPredicate *pwPred = [ICCloudSyncingObject predicateForPasswordProtectedObjects];
	NSPredicate *unmarkedPred = [ICCloudSyncingObject predicateForUnmarkedForDeletionObjects];
	NSPredicate *paperPred = [ICAttachment predicateForAllPaperKitBackedAttachments];
	expect(visiblePred != nil && [visiblePred evaluateWithObject:nil], "predicateForVisibleObjects is true predicate");
	expect(pwPred != nil && ![pwPred evaluateWithObject:nil], "predicateForPasswordProtectedObjects is false predicate");
	expect(unmarkedPred != nil && [unmarkedPred evaluateWithObject:nil], "predicateForUnmarkedForDeletionObjects is true predicate");
	expect(paperPred != nil && ![paperPred evaluateWithObject:nil], "predicateForAllPaperKitBackedAttachments is false predicate");
	expect([ICFolder predicateForVisibleObjects] != nil && [ICMedia predicateForVisibleObjects] != nil && [ICAttachment predicateForVisibleObjects] != nil, "subclasses inherit predicateForVisibleObjects");
	expect([[ICAccount allActiveAccountsInContext:nil] isEqual:[NSArray array]], "no active accounts");
	expect([[ICAccount allActiveCloudKitAccountsInContext:workerCtx] isEqual:[NSArray array]], "no active CloudKit accounts");
	expect([ICAccount cloudKitAccountInContext:workerCtx] == nil, "no CloudKit account object");
	expect(![ICAccount isCloudKitAccountAvailable], "no CloudKit account");
	expect([[ICNote notesMatchingPredicate:visiblePred context:workerCtx] isEqual:[NSArray array]], "no matching notes");
	expect([[ICAttachment attachmentsMatchingPredicate:visiblePred context:workerCtx] isEqual:[NSArray array]], "no matching attachments");
	expect([[ICInlineAttachment attachmentsMatchingPredicate:visiblePred context:workerCtx] isEqual:[NSArray array]], "no matching inline attachments");
	expect([[ICLegacyTombstone ic_objectsMatchingPredicate:visiblePred context:workerCtx] isEqual:[NSArray array]], "no legacy tombstones");
	expect([[ICNote ic_objectsMatchingPredicate:visiblePred context:workerCtx] isEqual:[NSArray array]], "no ic_objectsMatchingPredicate notes");
	expect([[ICFolder ic_objectsMatchingPredicate:visiblePred context:workerCtx] isEqual:[NSArray array]], "no ic_objectsMatchingPredicate folders");
	expect([[ICCloudSyncingObject ic_objectsMatchingPredicate:visiblePred context:workerCtx] isEqual:[NSArray array]], "no ic_objectsMatchingPredicate cloud objects");
	expect([[ICNote ic_objectIDsMatchingPredicate:visiblePred context:workerCtx] isEqual:[NSArray array]], "no note objectIDs");
	expect([[ICAttachment ic_objectIDsMatchingPredicate:visiblePred sortDescriptors:nil context:workerCtx] isEqual:[NSArray array]], "no attachment objectIDs");
	expect([[ICNote ic_objectIDsMatchingPredicate:visiblePred sortDescriptors:nil context:workerCtx] isEqual:[NSArray array]], "no sorted note objectIDs");
	BOOL hashtagSentinel = YES;
	[ICHashtag regenerateStandardizedContentForAllHashtagsInContext:workerCtx hasChanges:&hashtagSentinel];
	expect(hashtagSentinel == YES, "hashtag regeneration does not dereference hasChanges");
	[ICHashtag regenerateStandardizedContentForAllHashtagsInContext:workerCtx hasChanges:(void *)0x1];
	[ICHashtag regenerateStandardizedContentForAllHashtagsInContext:workerCtx hasChanges:NULL];
	__block int enumCalls = 0;
	void (^countBlock)(id, BOOL *) = ^(id obj, BOOL *stop) {
		(void)obj;
		(void)stop;
		++enumCalls;
	};
	[ICMedia enumerateMediaInContext:workerCtx batchSize:10 saveAfterBatch:NO usingBlock:countBlock];
	[ICAttachmentPreviewImage enumerateAttachmentPreviewImagesInContext:workerCtx batchSize:10 saveAfterBatch:NO usingBlock:countBlock];
	[ICAttachment enumerateAttachmentsInContext:workerCtx batchSize:10 visibleOnly:YES saveAfterBatch:NO usingBlock:countBlock];
	[ICInlineAttachment enumerateInlineAttachmentsInContext:workerCtx typeUTI:nil tokenContentIdentifier:nil batchSize:10 visibleOnly:YES saveAfterBatch:NO usingBlock:countBlock];
	[ICNote enumerateNotesInContext:workerCtx batchSize:10 visibleOnly:YES saveAfterBatch:NO usingBlock:countBlock];
	[ICMedia ic_enumerateObjectsMatchingPredicate:visiblePred sortDescriptors:nil relationshipKeyPathsForPrefetching:nil context:workerCtx batchSize:10 saveAfterBatch:NO usingBlock:countBlock];
	[ICAttachment ic_enumerateObjectsMatchingPredicate:visiblePred sortDescriptors:nil relationshipKeyPathsForPrefetching:nil context:workerCtx batchSize:10 saveAfterBatch:NO usingBlock:countBlock];
	[ICNote enumerateAllCloudObjectsInContext:workerCtx predicate:visiblePred sortDescriptors:nil relationshipKeyPathsForPrefetching:nil batchSize:10 saveAfterBatch:NO usingBlock:countBlock];
	expect(enumCalls == 0, "empty enumeration helpers do not invoke block");
	[ICAttachmentModel deletePreviewItemHardLinkURLsWithContext:workerCtx];
	trackedDeallocated = 0;
	TrackedObject *updaterCtx = [[TrackedObject alloc] init];
	ICParticipantUpdater *updater = [[ICParticipantUpdater alloc] initWithManagedObjectContext:(NSManagedObjectContext *)updaterCtx];
	[updaterCtx release];
	expect(updater != nil && [updater valueForKey:@"managedObjectContext"] == updaterCtx && trackedDeallocated == 0, "participant updater retains context");
	__block int updateCalls = 0;
	TrackedObject *updateCompletion = [[TrackedObject alloc] init];
	void (^updateBlock)(void) = ^{
		(void)updateCompletion;
		++updateCalls;
	};
	[updater updateWithCompletion:updateBlock];
	[updater updateWithCompletion:updateCompletion];
	[updater updateWithCompletion:nil];
	[updateCompletion release];
	// The block is called once, later; after that nothing holds it.
	for (int i = 0; i < 500 && updateCalls == 0; i++) usleep(10000);
	usleep(100000);
	expect(updateCalls == 1 && trackedDeallocated == 1, "updateWithCompletion calls the block once and keeps nothing");
	// A block with an NSError argument gets an error in that place, and NO before it, on another thread.
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	__block BOOL failed = NO;
	[cloud syncWithReason:@"test" completionHandler:^(BOOL success, NSError *error) {
		failed = !success && [error isKindOfClass:[NSError class]] && ![NSThread isMainThread];
		dispatch_semaphore_signal(done);
	}];
	expect(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0 && failed,
		"syncWithReason reports an error");
	__block BOOL first = NO;
	[ICCloudConfiguration loadSharedConfigurationWithCompletionHandler:^(NSError *error) {
		first = [error isKindOfClass:[NSError class]];
		dispatch_semaphore_signal(done);
	}];
	expect(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0 && first,
		"loadSharedConfiguration reports an error");
	dispatch_release(done);
	[updater release];
	expect(trackedDeallocated == 2, "participant updater releases context on dealloc");
	ICParticipantUpdater *nilUpdater = [[[ICParticipantUpdater alloc] initWithManagedObjectContext:nil] autorelease];
	expect(nilUpdater != nil && [nilUpdater valueForKey:@"managedObjectContext"] == nil, "participant updater handles nil context");
	expect([ICDeviceMigrationState deviceMigrationStateWithDeviceIdentifier:@"d" context:nil] == nil, "no device migration state");
	[ICSearchProfiler logProfilingWithMessage:@"search profile test"];
	[ICSearchProfiler logProfilingWithMessage:nil];
	NSOperationQueue *searchQueue = nil;
	NSOperationQueue *unnamedQueue = nil;
	@autoreleasepool {
		searchQueue = [ICSearchQueryOperation newOperationQueueWithName:@"notes.search.test"];
		unnamedQueue = [ICSearchQueryOperation newOperationQueueWithName:nil];
	}
	expect(searchQueue != nil && [searchQueue isKindOfClass:[NSOperationQueue class]]
	    && [[searchQueue name] isEqualToString:@"notes.search.test"], "newOperationQueueWithName returns +1 named queue");
	expect(unnamedQueue != nil && [unnamedQueue isKindOfClass:[NSOperationQueue class]]
	    && searchQueue != unnamedQueue, "newOperationQueueWithName returns distinct +1 queue for nil name");
	[searchQueue release];
	[unnamedQueue release];
	expect([[ICDeviceMigrationState deviceMigrationStatesByAccountIDInContext:nil] isEqual:[NSDictionary dictionary]], "no migration states by account");
	[ICMigrationUtilities fetchAndSetMigrationStateForAccountID:@"a" withCompletionHandler:nil];
	[ICMigrationUtilities updateAllLegacyAccountMigrationStatesInContext:nil];
	[ICMigrationUtilities deleteMigratedHTMLAccountsInContext:nil];
	[ICDataPersister deletePasteboardDataFiles];
	[ICRemoteFileAttachmentDownloader initializeDownloaderAfterDelayIfNecessary];
	[ICShareNotifier setShareNotifierEnabled:YES];
	[ICLocalAuthentication refreshBiometricsContext];
	[ICLocalAuthentication refreshHasPasscode];
	expect(![ICLocalAuthentication biometricsAvailable] && ![ICLocalAuthentication biometricsEnrolled] && ![ICLocalAuthentication biometricsLockedOut], "no biometrics available");
	expect(![authState isAuthenticated] && ![authState biometricsEnabledForAccount:nil], "not authenticated and biometrics disabled");
	ICCloudNotificationsController *cloudNotif = [ICCloudNotificationsController sharedController];
	expect(cloudNotif != nil && cloudNotif == [ICCloudNotificationsController sharedController], "shared cloud notifications controller");
	expect(![cloudNotif isSubscribedToMentionNotificationsForAccount:nil] && ![cloudNotif isSubscribedToMentionNotificationsForAccount:[NSNull null]], "not subscribed to mention notifications");
	trackedDeallocated = 0;
	TrackedObject *mentionAccount = [[TrackedObject alloc] init];
	[cloudNotif updateSubscriptionPreferenceForMentionNotifications:YES forAccount:mentionAccount];
	expect(![cloudNotif isSubscribedToMentionNotificationsForAccount:mentionAccount], "mention notification preference remains unsubscribed");
	[cloudNotif updateSubscriptionPreferenceForMentionNotifications:NO forAccount:nil];
	[mentionAccount release];
	expect(trackedDeallocated == 1, "updateSubscriptionPreferenceForMentionNotifications does not retain account");
	expect(![ICCryptoStrategyFactory shouldAuthenticateWithCustomPasswordForObject:nil], "no custom password auth");
	expect([ICDefaultAccountUtilities accountToAddSmartFolderWithModernContext:workerCtx] == nil, "no smart folder account");
	expect([ICDefaultAccountUtilities defaultAccountWithHTMLNoteContext:nil] == nil, "no default HTML account");
	expect([ICLegacyAccountUtilities legacyAccountForPrimaryICloudAccountWithContext:nil] == nil, "no legacy primary iCloud account");
	expect([ICAccount defaultAccountInContext:workerCtx] == nil && [ICAccount localAccountInContext:workerCtx] == nil, "no default or local account");
	expect([[ICAccount allActiveAccountsInContextSortedByAccountType:workerCtx] isEqual:[NSArray array]], "no sorted active accounts");
	expect(![ICNote containsUnduplicatableNotes:nil] && ![ICNote containsUnduplicatableNotes:[NSArray array]], "no unduplicatable notes");
	expect([ICNote noteWithUUID:@"u" context:workerCtx] == nil && [ICNote newEmptyNoteWithUUID:@"u" folder:nil] == nil, "no note lookup or creation without store");
	NSPredicate *attBrowserPred = [ICAttachment predicateForAttachmentBrowserWithContext:workerCtx];
	expect(attBrowserPred != nil && ![attBrowserPred evaluateWithObject:[[[NSObject alloc] init] autorelease]], "attachment browser predicate evaluates false without store");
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
