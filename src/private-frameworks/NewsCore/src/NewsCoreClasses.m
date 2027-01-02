// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>
#include <dispatch/dispatch.h>

// Stubs: the methods of these classes are not known.

// FCHeadline, FCPrivateDataController and the two fetch operations are only known as superclasses.
DARLING_STUB_CLASS(FCHeadline)
DARLING_STUB_CLASS(FCPrivateDataController)

DARLING_STUB_CLASS_OF(FCOperation, NSOperation)

@interface FCOperation (Main)
@end

@implementation FCOperation (Main)
// An FCOperation itself does nothing on macOS either. What a subclass should do is not known here, so it is canceled, for its
// caller to see that nothing was done.
- (void)main
{
	if ([self isMemberOfClass:[FCOperation class]]) return;
	NSLog(@"NewsCore: %@ is a stub", [self class]);
	[self cancel];
}
@end

DARLING_STUB_SUBCLASS(FCFetchOperation, FCOperation)
DARLING_STUB_SUBCLASS(FCMultiStepFetchOperation, FCFetchOperation)

DARLING_STUB_CLASS(FCAccountActionQueue)
DARLING_STUB_CLASS(FCAppActivationMonitor)
DARLING_STUB_CLASS(FCAppleAccount)
DARLING_STUB_CLASS(FCArticleController)
DARLING_STUB_CLASS(FCArticleDownloadService)
DARLING_STUB_CLASS(FCAssembly)
DARLING_STUB_CLASS(FCAssetManager)
DARLING_STUB_CLASS(FCAsyncOnceOperation)
DARLING_STUB_CLASS(FCAsyncSerialQueue)
DARLING_STUB_CLASS(FCBiomeSignalProvider)
DARLING_STUB_CLASS(FCBoostableOperationThrottler)
DARLING_STUB_CLASS(FCBundleSubscription)
DARLING_STUB_CLASS(FCBundleSubscriptionManager)
DARLING_STUB_CLASS(FCCancelHandler)
DARLING_STUB_CLASS(FCCloudContext)
DARLING_STUB_CLASS(FCConfigurationManager)
DARLING_STUB_CLASS(FCContextConfiguration)
DARLING_STUB_CLASS(FCDerivedPersonalizationData)
DARLING_STUB_CLASS(FCEntitlementService)
DARLING_STUB_CLASS(FCFeldsparIDProvider)
DARLING_STUB_CLASS(FCFileCoordinatedTodayDropbox)
DARLING_STUB_CLASS(FCFileCoordinatedTodayDropboxTransaction)
DARLING_STUB_CLASS(FCFileCoordinatedTodayPrivateDataTransactionQueue)
DARLING_STUB_CLASS(FCGeoUtilities)
DARLING_STUB_CLASS(FCGroupCancelHandler)
DARLING_STUB_CLASS(FCHeadlineExperimentalTitleProvider)
DARLING_STUB_CLASS(FCIssue)
DARLING_STUB_CLASS(FCIssueDownloadService)
DARLING_STUB_CLASS(FCItemExposureRegistryNames)
DARLING_STUB_CLASS(FCKeyedOperationQueue)
DARLING_STUB_CLASS(FCKeyValueStore)
DARLING_STUB_CLASS(FCMultiNetworkBehaviorMonitor)
DARLING_STUB_CLASS(FCNetworkBehaviorMonitor)
DARLING_STUB_CLASS(FCNetworkReachability)
DARLING_STUB_CLASS(FCNotificationController)
DARLING_STUB_CLASS(FCNotificationPoolService)
DARLING_STUB_CLASS(FCOfflineIssueList)
DARLING_STUB_CLASS(FCOfflineModeMonitor)
DARLING_STUB_CLASS(FCOnce)
DARLING_STUB_CLASS(FCPersonalizationBundleIDMapping)
DARLING_STUB_CLASS(FCPersonalizationFavorabilityScores)
DARLING_STUB_CLASS(FCPersonalizationFeature)
DARLING_STUB_CLASS(FCPersonalizationTodaySectionMapping)
DARLING_STUB_CLASS(FCPersonalizationURLMapping)
DARLING_STUB_CLASS(FCPersonalizationWhitelist)
DARLING_STUB_CLASS(FCPrivateDataSyncAvailability)
DARLING_STUB_CLASS(FCPurchaseController)
DARLING_STUB_CLASS(FCPuzzleController)
DARLING_STUB_CLASS(FCPuzzleDownloadService)
DARLING_STUB_CLASS(FCPuzzleTypeController)
DARLING_STUB_CLASS(FCReceiptRefresher)
DARLING_STUB_CLASS(FCRecipeDownloadService)
DARLING_STUB_CLASS(FCRemoteDefaults)
DARLING_STUB_CLASS(FCResource)
DARLING_STUB_CLASS(FCSportsEventController)
DARLING_STUB_CLASS(FCSubscriptionController)
DARLING_STUB_CLASS(FCTag)
DARLING_STUB_CLASS(FCTagController)
DARLING_STUB_CLASS(FCTaskScheduler)

@interface FCTaskScheduler (Methods)
+ (dispatch_queue_t)lowPriorityQueue;
+ (void)scheduleLowPriorityBlock:(dispatch_block_t)block;
+ (void)pushHighPriorityTaskInFlight;
+ (void)popHighPriorityTaskInFlight;
@end

@implementation FCTaskScheduler (Methods)

// GUESS from the name: a single serial utility-priority queue shared across callers.
+ (dispatch_queue_t)lowPriorityQueue
{
	static dispatch_queue_t queue;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		dispatch_queue_attr_t attr = dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_UTILITY, 0);
		queue = dispatch_queue_create("org.darlinghq.NewsCore.FCTaskScheduler.lowPriority", attr);
	});
	return queue;
}

// GUESS from the name: runs the block asynchronously on lowPriorityQueue without deferring on high-priority tasks.
+ (void)scheduleLowPriorityBlock:(dispatch_block_t)block
{
	if (!block) return;
	dispatch_async([self lowPriorityQueue], block);
}

// GUESS: accepted as no-ops so callers do not hit stub forwarding or suspend lowPriorityQueue indefinitely.
+ (void)pushHighPriorityTaskInFlight
{
}

+ (void)popHighPriorityTaskInFlight
{
}

@end

@interface NSArray (FCAdditions)
- (NSArray *)fc_subarrayUpToCountInclusive:(NSUInteger)count;
- (BOOL)fc_containsObjectPassingTest:(BOOL (^)(id obj))test;
@end

@implementation NSArray (FCAdditions)

// GUESS from the name: returns an immutable prefix of at most count elements.
- (NSArray *)fc_subarrayUpToCountInclusive:(NSUInteger)count
{
	NSUInteger total = [self count];
	if (count >= total) return [NSArray arrayWithArray:self];
	return [self subarrayWithRange:NSMakeRange(0, count)];
}

// GUESS from the name: returns YES if any element satisfies test, short-circuiting on the first match.
- (BOOL)fc_containsObjectPassingTest:(BOOL (^)(id obj))test
{
	if (!test) return NO;
	for (id obj in self) {
		if (test(obj)) return YES;
	}
	return NO;
}

@end

@interface NSOperationQueue (FCAdditions)
+ (NSOperationQueue *)fc_sharedConcurrentQueue;
@end

@implementation NSOperationQueue (FCAdditions)

// GUESS from the name: returns a singleton concurrent NSOperationQueue shared across callers.
+ (NSOperationQueue *)fc_sharedConcurrentQueue
{
	static NSOperationQueue *queue;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		queue = [[NSOperationQueue alloc] init];
		[queue setName:@"org.darlinghq.NewsCore.sharedConcurrentQueue"];
		[queue setMaxConcurrentOperationCount:NSOperationQueueDefaultMaxConcurrentOperationCount];
	});
	return queue;
}

@end
@interface FCAppleAccount (Methods)
+ (instancetype)sharedAccount;
@end

@implementation FCAppleAccount (Methods)

// GUESS from the name: one account object for the process.
+ (instancetype)sharedAccount
{
	return DarlingStubSharedObject(self);
}

@end

@interface FCAccountActionQueue (Methods)
- (instancetype)initWithFileURL:(NSURL *)fileURL;
@end

@implementation FCAccountActionQueue (Methods)

// The URL is only kept: what the queue stores there is not known.
- (instancetype)initWithFileURL:(NSURL *)fileURL
{
	if ((self = [super init]))
		objc_setAssociatedObject(self, @selector(initWithFileURL:), fileURL, OBJC_ASSOCIATION_RETAIN);
	return self;
}

@end

@interface NSDate (FCAdditions)
- (BOOL)fc_isEarlierThan:(NSDate *)date;
@end

@implementation NSDate (FCAdditions)

// GUESS from the name: strictly before. NO without a date to compare with.
- (BOOL)fc_isEarlierThan:(NSDate *)date
{
	return date != nil && [self compare:date] == NSOrderedAscending;
}

@end

@interface NSProcessInfo (FCAdditions)
- (NSDate *)fc_processLaunchDate;
@end

@implementation NSProcessInfo (FCAdditions)

// A stub on purpose. News compares file dates with it, apparently to remove older files, and which directory it takes is
// not known. With nil the comparison is NO.
- (NSDate *)fc_processLaunchDate
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{ NSLog(@"NewsCore: -[NSProcessInfo fc_processLaunchDate] is a stub"); });
	return nil;
}

@end

@interface NSURLRequest (FCAdditions)
+ (void)setupFeldsparUserAgent;
@end

@implementation NSURLRequest (FCAdditions)

// The user agent that this sets up is not known, so none is set.
+ (void)setupFeldsparUserAgent
{
	NSLog(@"NewsCore: +[NSURLRequest setupFeldsparUserAgent] is a stub");
}

@end

DARLING_STUB_CLASS(FCThreadSafeMutableArray)
DARLING_STUB_CLASS(FCVanityURLRedirectService)

DARLING_STUB_SUBCLASS(FCArticleHeadline, FCHeadline)
DARLING_STUB_SUBCLASS(FCArticleHeadlinesFetchOperation, FCMultiStepFetchOperation)
DARLING_STUB_SUBCLASS(FCAssetsFetchOperation, FCFetchOperation)
DARLING_STUB_SUBCLASS(FCIssueReadingHistory, FCPrivateDataController)
DARLING_STUB_SUBCLASS(FCReadingHistory, FCPrivateDataController)
DARLING_STUB_SUBCLASS(FCResourcesFetchOperation, FCMultiStepFetchOperation)
DARLING_STUB_SUBCLASS(FCTagIDFeature, FCPersonalizationFeature)
