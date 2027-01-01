// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The names of NewsCore that News and Stocks import, and the functions, with the results of macOS 26.7.3.
// Build on a Mac: clang newscore.m -framework Foundation

#import <Foundation/Foundation.h>
#include <crt_externs.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>

#define CALL(type, name, ...) ((type (*)(__VA_ARGS__))dlsym(framework, #name))

// A superclass and the classes that derive from it
static const char *const classes[][2] = {
	{ "FCFetchOperation",
		"FCAssetsFetchOperation " },
	{ "FCHeadline",
		"FCArticleHeadline " },
	{ "FCMultiStepFetchOperation",
		"FCArticleHeadlinesFetchOperation FCResourcesFetchOperation " },
	{ "FCPersonalizationFeature",
		"FCTagIDFeature " },
	{ "FCPrivateDataController",
		"FCIssueReadingHistory FCReadingHistory " },
	{ "NSObject",
		"FCAccountActionQueue FCAppActivationMonitor FCAppleAccount FCArticleController FCArticleDownloadService "
		"FCAssembly FCAssetManager FCAsyncOnceOperation FCAsyncSerialQueue FCBiomeSignalProvider "
		"FCBoostableOperationThrottler FCBundleSubscription FCBundleSubscriptionManager FCCancelHandler FCCloudContext "
		"FCConfigurationManager FCContextConfiguration FCDerivedPersonalizationData FCEntitlementService "
		"FCFeldsparIDProvider FCFileCoordinatedTodayDropbox FCFileCoordinatedTodayDropboxTransaction "
		"FCFileCoordinatedTodayPrivateDataTransactionQueue FCGeoUtilities FCGroupCancelHandler "
		"FCHeadlineExperimentalTitleProvider FCIssue FCIssueDownloadService FCItemExposureRegistryNames "
		"FCKeyedOperationQueue FCKeyValueStore FCMultiNetworkBehaviorMonitor FCNetworkBehaviorMonitor "
		"FCNetworkReachability FCNotificationController FCNotificationPoolService FCOfflineIssueList "
		"FCOfflineModeMonitor FCOnce FCPersonalizationBundleIDMapping FCPersonalizationFavorabilityScores "
		"FCPersonalizationFeature FCPersonalizationTodaySectionMapping FCPersonalizationURLMapping "
		"FCPersonalizationWhitelist FCPrivateDataSyncAvailability FCPurchaseController FCPuzzleController "
		"FCPuzzleDownloadService FCPuzzleTypeController FCReceiptRefresher FCRecipeDownloadService FCRemoteDefaults "
		"FCResource FCSportsEventController FCSubscriptionController FCTag FCTagController FCTaskScheduler "
		"FCThreadSafeMutableArray FCVanityURLRedirectService " },
	{ "NSOperation",
		"FCOperation " },
};

// Functions without a check of their result, and data
static const char symbols[] =
	"FCAggregateFetchResultWithFetchResults FCPersonalizationBaselineClicksMultiplerForTagID "
	"FCThumbnailForHeadlineMinimumSize FCUpdateSharedAudioPlaybackState "
	"FCURLForContainerizedUserAccountDocumentDirectory FCAnalyticsLog FCAutoFavoritesLog FCBiomeLog FCDefaultLog "
	"FCDiagnosticsLog FCOperationLog FCPersonalizationLog FCPPTLog FCPrivateDataLog FCProgressivePersonalizationLog "
	"FCPushNotificationsLog FCTranslationLog ";

static const char *const strings[][2] = {
	{ "FCArticleListPathComponent", "articleList" },
	{ "FCAudioConfigEnabledSharedPreferenceKey", "audio_config_enabled" },
	{ "FCAudioPlaybackArticleIDSharedPreferenceKey", "audio_playback_article_id" },
	{ "FCAudioPlaybackStateSharedPreferenceKey", "audio_playback_state" },
	{ "FCClearCacheOnNextLaunchSharedPreferenceKey", "should_clear_cache_on_next_launch" },
	{ "FCContentEnvironmentSharedPreferenceKey", "content_environment" },
	{ "FCDefaultsSuiteName", "com.apple.newscore" },
	{ "FCEnableSolitaireGrouping", "enable_solitaire_grouping" },
	{ "FCExcerptURLScheme", "news-excerpt" },
	{ "FCExcludeHiddenFeedsCurrentSharedPreferenceKey", "exclude_hidden_feeds" },
	{ "FCNotificationArticleCategory", "extension-article" },
	{ "FCNotificationChannelNotificationSupportCategory", "channel-notification-support" },
	{ "FCNotificationChannelsRefreshFrequencyKey", "notification_channels_refresh_frequency" },
	{ "FCNotificationManagerLastDeclinedNotificationDateKey", "FRNotificationManagerLastDeclinedNotificationDateKey" },
	{ "FCNotificationMarketingExtensionBundleIdentifier", "com.apple.news.marketingnotificationextension" },
	{ "FCNotificationPayloadArticleIDKey", "aid" },
	{ "FCNotificationPayloadExcerptKey", "ex" },
	{ "FCNotificationPayloadNewsKey", "news" },
	{ "FCNotificationPayloadPublishDateKey", "pd" },
	{ "FCNotificationPayloadPublisherLogoCompactURLKey", "plc2" },
	{ "FCNotificationPayloadPublisherLogoURLKey", "pl2" },
	{ "FCNotificationPayloadPublisherNameCompactKey", "pnc" },
	{ "FCNotificationPayloadPublisherNameKey", "pn" },
	{ "FCNotificationPayloadSourceChannelIDKey", "cid" },
	{ "FCNotificationPayloadThumbnailURLKey", "tn2" },
	{ "FCNotificationPayloadTitleKey", "ti" },
	{ "FCOnboardingVersionToResetTo", "onboarding_version_to_reset_to" },
	{ "FCOperationPurposeArticle", "article" },
	{ "FCPPTTestNameKey", "ppt_test_name" },
	{ "FCPeaceOnboardingCompletedKey", "onboarding_completed" },
	{ "FCPersonalizationClearSuggestions", "personalization_clear_suggestions" },
	{ "FCPersonalizationDisregardTimeForSuggestions", "personalization_disregard_time_for_suggestions" },
	{ "FCPersonalizationScriptKey", "personalization_script" },
	{ "FCPersonalizationSimulateSuggestions", "personalization_simulate_suggestions" },
	{ "FCPrimaryLanguageKey", "primary_language" },
	{ "FCPurchaseListChangedNotificationName", "PurchaseListChangedNotification" },
	{ "FCRunningUIAutomationTestsSharedPreferenceKey", "running_ui_automation" },
	{ "FCSensitiveDefaultsSuiteName", "com.apple.newscore2" },
	{ "FCShouldResetOnboardingVersion", "reset_onboarding_version" },
	{ "FCSimulateAppObsolescenceSharedPreferenceKey", "simulate_app_obsolescence" },
	{ "FCSimulateHardwareObsolescenceSharedPreferenceKey", "simulate_hardware_obsolescence" },
	{ "FCSimulateOSObsolescenceSharedPreferenceKey", "simulate_os_obsolescence" },
	{ "FCSimulateServerSidePrivateDataReset", "simulate_server_side_data_reset" },
	{ "FCStorefrontSharedPreferenceKey", "storefront" },
	{ "FCUserActionDatePathComponent", "userActionTime" },
	{ "FCWhitetailOnboardingNeededKey", "feldspar_needs_whats_new" },
	{ "FCWidgetArticleListArticleID", "articleID" },
	{ "FCWidgetArticleListArticleRecordData", "articleRecordData" },
	{ "FCWidgetArticleListFlintDocumentURL", "flintDocumentURL" },
	{ "FCWidgetArticleListParentIssueRecordData", "masterIssueRecordData" },
	{ "FCWidgetArticleListReferralItemQueryItemName", "widgetArticleList" },
	{ "FCWidgetArticleListSectionName", "sectionName" },
	{ "FCWidgetArticleListSourceChannelID", "sourceChannelID" },
	{ "FCWidgetArticleListSourceChannelRecordData", "sourceChannelRecordData" },
	{ "FCWidgetEngagementFilePathQueryItemName", "wef" },
	{ "FCWidgetModeGroupIDPathComponent", "widgetModeGroupID" },
	{ "FCWidgetOnboardingVersionSharedPreferenceKey", "onboarding_version_widget" },
};

static void *framework;
static int failures;

static void expect(BOOL right, const char *what)
{
	if (right) return;
	printf("FAIL: %s\n", what);
	failures++;
}

static void testNames(void)
{
	for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
		for (NSString *each in [[NSString stringWithUTF8String:classes[i][1]] componentsSeparatedByString:@" "]) {
			if (![each length]) continue;
			Class class = (Class)dlsym(framework, [[@"OBJC_CLASS_$_" stringByAppendingString:each] UTF8String]);
			expect(class && !strcmp(class_getName(class_getSuperclass(class)), classes[i][0]), [each UTF8String]);
#ifdef DARLING
			// The classes are stubs here: a message that nobody implements gives nil.
			expect(![class performSelector:@selector(darlingTestMessage)]
				&& ![[[[class alloc] init] autorelease] performSelector:@selector(darlingTestMessage)], [each UTF8String]);
#endif
		}
	}
	for (NSString *each in [[NSString stringWithUTF8String:symbols] componentsSeparatedByString:@" "])
		expect(![each length] || dlsym(framework, [each UTF8String]), [each UTF8String]);
	for (size_t i = 0; i < sizeof(strings) / sizeof(strings[0]); i++) {
		NSString *const *value = dlsym(framework, strings[i][0]);
		expect(value && [*value isEqualToString:[NSString stringWithUTF8String:strings[i][1]]], strings[i][0]);
	}
}

static void testValues(void)
{
	id (*cast)(Class, id) = CALL(id, FCDynamicCast, Class, id), (*checked)(Class, id) = CALL(id, FCCheckedDynamicCast, Class, id);
	Class string = [NSString class];
	expect(cast(string, @"x") && !cast(string, @1) && !cast(string, nil), "FCDynamicCast");
	expect(checked(string, @"x") && !checked(string, @1) && !checked(string, nil), "FCCheckedDynamicCast");
	id (*protocolCast)(Protocol *, id) = CALL(id, FCProtocolCast, Protocol *, id);
	expect(protocolCast(@protocol(NSCopying), @"x") && !protocolCast(@protocol(NSCopying), [[NSObject new] autorelease]), "FCProtocolCast");

	static const struct { const char *text; long number; } versions[] = { { "1.0", 1000000 }, { "10.2", 10002000 }, { "1.2.3", 1002003 },
		{ "11", 11000000 }, { "1.2.3.4", 1002003 }, { "0.9", 9000 }, { "", 0 }, { "a", 0 }, { "100.0.1", 100000001 } };
	for (size_t i = 0; i < sizeof(versions) / sizeof(versions[0]); i++)
		expect(CALL(long, FCIntegerRepresentationOfBundleShortVersionString, id)([NSString stringWithUTF8String:versions[i].text]) == versions[i].number,
			versions[i].text);
	for (long i = -2; i < 25; i++)
		expect(CALL(BOOL, FCAccountQueueIsDestructiveActionType, long)(i) == (i == 3 || i == 6), "FCAccountQueueIsDestructiveActionType");

	srandom(5);
	double first = CALL(double, FCRandom, void)();
	srandom(5);
	expect(first == random() / 2147483647.0 && first >= 0 && first <= 1, "FCRandom");

	expect([[CALL(NSBundle *, FCBundle, void)() bundlePath] hasSuffix:@"/NewsCore.framework"], "FCBundle");
	static const char *const suites[][2] = { { "NewsCoreUserDefaults", "com.apple.newscore" }, { "NewsCoreSensitiveUserDefaults", "com.apple.newscore2" } };
	for (int i = 0; i < 2; i++) {
		NSUserDefaults *defaults = ((NSUserDefaults *(*)(void))dlsym(framework, suites[i][0]))();
		NSUserDefaults *same = [[[NSUserDefaults alloc] initWithSuiteName:[NSString stringWithUTF8String:suites[i][1]]] autorelease];
		[defaults setInteger:7 forKey:@"darlingTest"];
		expect([same integerForKey:@"darlingTest"] == 7, suites[i][0]);
		[defaults removeObjectForKey:@"darlingTest"];
	}
}

static void testPlaces(void)
{
	static const char *const places[][2] = {
		{ "FCBaseURLForSharedPrivateData", "Group%20Containers/group.com.apple.news/com.apple.news.public-com.apple.news.private-production/" },
		{ "FCURLForTodayDropbox",
			"Group%20Containers/group.com.apple.news/com.apple.news.public-com.apple.news.private-production/todayWidgetDropboxData" },
		{ "FCURLForTodayPrivateDataTransactionQueue",
			"News/com.apple.news.public-com.apple.news.private-production/todayPrivateDataTransactionQueue" },
		{ "FCURLForAccountActionQueue", "News/actionQueue" },
		{ "FCURLForContainerizedUserAccountHomeDirectory", "" },
		{ "FCURLForContainerizedUserAccountCachesDirectory", "Caches/" },
	};
	NSString *library = [[NSURL fileURLWithPath:[NSHomeDirectory() stringByAppendingPathComponent:@"Library"] isDirectory:YES] absoluteString];
	for (size_t i = 0; i < sizeof(places) / sizeof(places[0]); i++) {
		NSURL *url = ((NSURL *(*)(void))dlsym(framework, places[i][0]))();
		expect([[url absoluteString] isEqualToString:[library stringByAppendingString:[NSString stringWithUTF8String:places[i][1]]]], places[i][0]);
	}
	expect([[CALL(NSURL *, FCURLForAppleInternalLibraryBundlesDirectory, void)() absoluteString]
		isEqualToString:@"file:///AppleInternal/Library/Bundles/"], "FCURLForAppleInternalLibraryBundlesDirectory");
}

#ifdef DARLING
// Darling has no sandbox, so an application gets the directories of its container, or nil. The checks run in a copy of
// this program in a bundle, with a home directory of its own.
static void checkContainer(const char *const expected[2])
{
	static const char *const functions[] = { "FCURLForContainerizedUserAccountHomeDirectory",
		"FCURLForContainerizedUserAccountCachesDirectory" };
	for (int i = 0; i < 2; i++) {
		NSURL *url = ((NSURL *(*)(void))dlsym(framework, functions[i]))();
		NSString *path = strcmp(expected[i], "nil")
			? [NSHomeDirectory() stringByAppendingPathComponent:[NSString stringWithUTF8String:expected[i]]] : nil;
		expect(path ? [[url path] isEqualToString:path] : url == nil, functions[i]);
	}
}

#define DATA @"Library/Containers/org.example.places/Data"

static void testContainers(void)
{
	static const char home[] = "Library/Containers/org.example.places/Data/Library";
	static const char caches[] = "Library/Containers/org.example.places/Data/Library/Caches";
	static const struct {
		NSString *identifier; // nil: none in Info.plist
		NSString *directory, *link, *target; // relative to the home directory
		const char *expected[2];
	} cases[] = {
		{ @"org.example.places", nil, nil, nil, { home, caches } }, // nothing there yet
		{ @"org.example.places", DATA @"/Library/Caches", nil, nil, { home, caches } },
		{ nil, nil, nil, nil, { "nil", "nil" } },
		{ @"", nil, nil, nil, { "nil", "nil" } },
		{ @".", nil, nil, nil, { "nil", "nil" } },
		{ @"..", nil, nil, nil, { "nil", "nil" } },
		{ @"../..", nil, nil, nil, { "nil", "nil" } },
		{ @"org/example", nil, nil, nil, { "nil", "nil" } },
		{ @"org.example.places", @"Library", @"Library/Containers", @".", { "nil", "nil" } },
		{ @"org.example.places", @"Library/Containers", @"Library/Containers/org.example.places", @"..", { "nil", "nil" } },
		{ @"org.example.places", DATA, DATA @"/Library", @"../../..", { "nil", "nil" } },
		{ @"org.example.places", DATA @"/Library", DATA @"/Library/Caches", @"../../../../Caches", { home, "nil" } },
	};
	NSFileManager *files = [NSFileManager defaultManager];
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		NSString *folder = [NSTemporaryDirectory() stringByAppendingPathComponent:[[NSUUID UUID] UUIDString]];
		NSString *user = [folder stringByAppendingPathComponent:@"home"];
		NSString *contents = [folder stringByAppendingPathComponent:@"Places.app/Contents"];
		NSString *program = [contents stringByAppendingPathComponent:@"MacOS/places"];
		[files createDirectoryAtPath:[program stringByDeletingLastPathComponent] withIntermediateDirectories:YES attributes:nil error:NULL];
		[files createDirectoryAtPath:user withIntermediateDirectories:YES attributes:nil error:NULL];
		[files copyItemAtPath:[[NSBundle mainBundle] executablePath] toPath:program error:NULL];
		NSMutableDictionary *info = [NSMutableDictionary dictionaryWithObjectsAndKeys:@"places", @"CFBundleExecutable",
			@"APPL", @"CFBundlePackageType", nil];
		if (cases[i].identifier) [info setObject:cases[i].identifier forKey:@"CFBundleIdentifier"];
		[info writeToFile:[contents stringByAppendingPathComponent:@"Info.plist"] atomically:YES];
		if (cases[i].directory)
			[files createDirectoryAtPath:[user stringByAppendingPathComponent:cases[i].directory]
				withIntermediateDirectories:YES attributes:nil error:NULL];
		if (cases[i].link)
			expect([files createSymbolicLinkAtPath:[user stringByAppendingPathComponent:cases[i].link]
				withDestinationPath:cases[i].target error:NULL], "link in the home directory");

		setenv("CFFIXED_USER_HOME", [user fileSystemRepresentation], 1);
		pid_t pid;
		int status = -1;
		char *arguments[] = { (char *)[program fileSystemRepresentation], (char *)cases[i].expected[0],
			(char *)cases[i].expected[1], NULL };
		BOOL ran = posix_spawn(&pid, arguments[0], NULL, NULL, arguments, *_NSGetEnviron()) == 0
			&& waitpid(pid, &status, 0) == pid && status == 0;
		unsetenv("CFFIXED_USER_HOME");
		if (!ran) printf("container case %zu\n", i);
		expect(ran, "directories of an application");
		[files removeItemAtPath:folder error:NULL];
	}
}
#endif

static void testQueues(void)
{
	__block int runs = 0;
	void (*ifNonNil)(id, void (^)(id)) = CALL(void, FCPerformIfNonNil, id, void (^)(id));
	ifNonNil(nil, ^(id object) { runs += 10; });
	ifNonNil(@"x", ^(id object) { runs += [object isEqual:@"x"]; });
	expect(runs == 1, "FCPerformIfNonNil");

	void (*onMain)(dispatch_block_t) = CALL(void, FCPerformBlockOnMainThread, dispatch_block_t);
	onMain(^{ runs++; });
	expect(runs == 2, "FCPerformBlockOnMainThread on the main thread");
	__block BOOL ran = NO, waited = NO;
	dispatch_semaphore_t returned = dispatch_semaphore_create(0);
	dispatch_async(dispatch_get_global_queue(0, 0), ^{
		onMain(^{ ran = [NSThread isMainThread]; CFRunLoopStop(CFRunLoopGetMain()); });
		waited = ran; // The main thread is still in dispatch_semaphore_wait.
		dispatch_semaphore_signal(returned);
	});
	expect(!dispatch_semaphore_wait(returned, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) && !waited, "FCPerformBlockOnMainThread waits");
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 5, false);
	expect(ran, "FCPerformBlockOnMainThread from another thread");

	dispatch_queue_t (*queueFor)(long) = CALL(dispatch_queue_t, FCDispatchQueueForQualityOfService, long);
	static const long valid[] = { 0x9, 0x11, 0x15, 0x19, 0x21 }, invalid[] = { 0, 5, -1 };
	for (int i = 0; i < 5; i++) expect(queueFor(valid[i]) == dispatch_get_global_queue(valid[i], 0), "FCDispatchQueueForQualityOfService");
	for (int i = 0; i < 3; i++) expect(queueFor(invalid[i]) == dispatch_get_global_queue(0, 0), "FCDispatchQueueForQualityOfService without a class");

	dispatch_queue_t queue = dispatch_queue_create("news", NULL);
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	__block qos_class_t class = 0;
	__block int right = 0;
	dispatch_block_t block = ^{
		class = qos_class_self();
		right += !strcmp(dispatch_queue_get_label(DISPATCH_CURRENT_QUEUE_LABEL), "news");
		dispatch_semaphore_signal(done);
	};
	CALL(void, FCDispatchAsyncWithQualityOfService, dispatch_queue_t, long, dispatch_block_t)(queue, QOS_CLASS_USER_INITIATED, block);
	expect(!dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) && right == 1, "FCDispatchAsyncWithQualityOfService");
#ifdef DARLING
	(void)class; // Darling's threads have no quality of service class.
#else
	expect(class == QOS_CLASS_USER_INITIATED, "FCDispatchAsyncWithQualityOfService: class");
#endif
	CALL(void, FCDispatchAsyncWithQoSPropagation, dispatch_queue_t, dispatch_block_t)(queue, block);
	expect(!dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) && right == 2, "FCDispatchAsyncWithQoSPropagation");
	static const long numbers[] = { -1, 0, 5, 7, 0x9, 0x11, 0x21 };
	static const qos_class_t classesOf[] = { 0x15, 0x15, 0x15, 0x15, 0x9, 0x11, 0x21 };
	for (int i = 0; i < 7; i++) {
		CALL(void, FCDispatchAsyncWithQualityOfService, dispatch_queue_t, long, dispatch_block_t)(queue, numbers[i], block);
		expect(!dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) && right == 3 + i, "FCDispatchAsyncWithQualityOfService: number");
#ifndef DARLING
		expect(class == classesOf[i], "FCDispatchAsyncWithQualityOfService: class of a number");
#endif
	}
	(void)classesOf;

	BOOL (*isEmpty)(dispatch_group_t) = CALL(BOOL, FCDispatchGroupIsEmpty, dispatch_group_t);
	void (*notify)(dispatch_group_t, dispatch_queue_t, dispatch_time_t, void (^)(BOOL)) =
		CALL(void, FCDispatchGroupNotifyWithTimeout, dispatch_group_t, dispatch_queue_t, dispatch_time_t, void (^)(BOOL));
	__block int results = 0; // 1 for each empty group, 100 for each timeout
	void (^result)(BOOL) = ^(BOOL timedOut) { results += timedOut ? 100 : 1; dispatch_semaphore_signal(done); };
	dispatch_group_t group = dispatch_group_create();
	expect(isEmpty(group), "FCDispatchGroupIsEmpty of an empty group");
	dispatch_group_enter(group);
	expect(!isEmpty(group), "FCDispatchGroupIsEmpty of a group in use");
	notify(group, queue, dispatch_time(DISPATCH_TIME_NOW, 100 * NSEC_PER_MSEC), result);
	expect(!dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) && results == 100, "FCDispatchGroupNotifyWithTimeout: timeout");
	notify(group, queue, dispatch_time(DISPATCH_TIME_NOW, 60 * NSEC_PER_SEC), result);
	dispatch_group_leave(group);
	expect(!dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)), "FCDispatchGroupNotifyWithTimeout: empty group");
	expect(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 300 * NSEC_PER_MSEC)) && results == 101, "FCDispatchGroupNotifyWithTimeout runs twice");
	notify(group, queue, 1, result); // A time that is over comes before the empty group.
	expect(!dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) && results == 201, "FCDispatchGroupNotifyWithTimeout: past time");
	dispatch_group_enter(group);
	notify(group, queue, DISPATCH_TIME_FOREVER, result);
	expect(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 200 * NSEC_PER_MSEC)), "FCDispatchGroupNotifyWithTimeout: no timeout");
	dispatch_group_leave(group);
	expect(!dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) && results == 202, "FCDispatchGroupNotifyWithTimeout: forever");
	dispatch_release(group);
	dispatch_release(queue);
}

static void testOperation(void)
{
	NSOperation *operation = [[[(Class)dlsym(framework, "OBJC_CLASS_$_FCOperation") alloc] init] autorelease];
	[operation start];
	expect([operation isFinished] && ![operation isCancelled], "FCOperation");
#ifdef DARLING
	// What the subclasses should do is not known here, so they are canceled.
	operation = [[[(Class)dlsym(framework, "OBJC_CLASS_$_FCAssetsFetchOperation") alloc] init] autorelease];
	[operation start];
	expect([operation isFinished] && [operation isCancelled], "FCAssetsFetchOperation");
#endif
}

int main(int argc, char **argv)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	setvbuf(stdout, NULL, _IOLBF, 0);

	framework = dlopen("/System/Library/PrivateFrameworks/NewsCore.framework/NewsCore", RTLD_NOW);
	if (!framework) {
		printf("FAIL: %s\nFAILED\n", dlerror());
		return 1;
	}
#ifdef DARLING
	if (argc == 3) {
		checkContainer((const char *const *)argv + 1);
		return failures != 0;
	}
#endif
	testNames();
	testValues();
	testPlaces();
#ifdef DARLING
	testContainers();
#endif
	testQueues();
	testOperation();
	puts(failures ? "FAILED" : "PASS");
	[pool drain];
	return failures != 0;
}
