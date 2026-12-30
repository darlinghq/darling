// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names of three private frameworks that Photos imports, with the results of macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_stub_photos.m -framework AppKit -framework CoreMedia

#import <Foundation/Foundation.h>
#import <CoreMedia/CoreMedia.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <os/log.h>
#include <stdio.h>

#ifndef ROOT
#define ROOT ""
#endif
#define CALL(type, name, ...) ((type (*)(__VA_ARGS__))find(#name))

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/PhotoFoundationLegacy.framework/PhotoFoundationLegacy",
		"PFAction:NSObject PFActionGroup:PFAction PFBackgroundServiceManager:NSObject "
		"PFBackgroundServiceManagerCategory:NSObject PFBlockControl:NSObject PFBookmarkCoordinator:NSObject "
		"PFCache:NSObject PFCacheApproximateLRUMaximumCountPolicy:PFCachePolicy PFCachePolicy:NSObject "
		"PFCanceler:NSObject PFCancelerObserver:NSObject PFChecksum:NSObject "
		"PFDateRangeStringRepresentationController:NSObject PFDeferredInitialization:PFInitialization "
		"PFDeferredInitializationTrigger:PFInitializationWorkItemTrigger "
		"PFDirectMessagingMulticaster:PFMulticaster PFDispatchQueue:NSObject "
		"PFDispatchQueueClearingExtension:PFDispatchQueueExtension PFDispatchQueueExtension:NSObject "
		"PFDispatchQueueRunBlockExtension:PFDispatchQueueExtension PFFile:NSObject PFInitialization:NSObject "
		"PFInitializationWorkItem:NSObject PFInitializationWorkItemTrigger:PFInitialization PFLogger:NSObject "
		"PFMulticaster:NSObject PFNotification:NSObject PFSandboxEnvironment:NSObject "
		"PFSerialQueue:PFDispatchQueue PFStateMachine:NSObject PFStateMachineGraph:NSObject "
		"PFStateMachineNode:NSObject PFString:NSObject PFTimeIntervalCoalescer:NSObject PFURLEventHandler:NSObject "
		"PFUtilities:NSObject PFUtilityAction:PFAction PFUuidData:NSData PFWeakContainer:NSObject "
		"PFWeakHash:PFWeakContainer PFWorkBatch:NSObject PFWorkContext:NSObject ",
		"PFWorkContextWasAddedNotificationName PFWorkContextWasRemovedNotificationName "
		"PFWorkContextWasUpdatedNotificationName PFCMTimeRangeDescription "
		"PFDateRangeStringRepresentationControllerNonExpiringTimeInterval pf_dispatch_seconds "
		"PFInitializationSetAdditionalClasses PFMainRunLoopPerformAfter PFMainRunLoopPerformAsync PF_runOnce "
		"_PFThreadName " },
	{ "/System/Library/PrivateFrameworks/PhotoLibraryServicesCore.framework/PhotoLibraryServicesCore",
		"PLDiskController:NSObject PLFileSystemCapabilities:NSObject PLFileUtilities:NSObject "
		"PLImageFormat:NSObject PLLibraryMigrationMessageTracer:NSObject PLPhotoLibraryPathManager:NSObject ",
		"PLAdjustmentDataBlobKey PLAdjustmentFormatIdentifierKey PLAdjustmentFormatVersionKey "
		"PLAdjustmentRenderTypesKey PLAppIntentsExecutionGetLog PLContentPrivacyUIGetLog PLCuratedLibraryGetLog "
		"PLDebugEnableCoreDataMultithreadedAsserts PLDeviceSupportsEnhancedVisualSearch pl_dispatch_on_main_queue "
		"PLDoesIndicatorFileExistAtPath PLDuplicateDetectionGetLog PLGetSandboxExtensionToken PLGridZeroGetLog "
		"PLHasInternalUI PLIsContentPrivacyEnabled PLIsFeaturedContentAllowed PLIsLockdownMode "
		"PLLocalizedCountDescription PLLocalizedKeyForAssetType PLMakeIndicatorFileExistAtPath PLMemoriesGetLog "
		"PLOneUpGetLog PLPeopleGetLog PLPhotoEditGetLog PLPhotoSharingGetLog PLPhotosSearchGetLog PLPPTGetLog "
		"PLPreferencesGetLog PLSearchUISpotlightGetLog PLServicesLivePortraitLocalizedFrameworkString "
		"PLServicesLocalizedFrameworkString PLServicesLocalizedFrameworkStringForAssetsd "
		"PLServicesSharedLibraryLocalizedFrameworkString PLSetContentPrivacyEnabled PLSetFeaturedContentAllowed "
		"PLSetShouldExcludeLocationWhenSharing PLSharedAlbumsGetLog PLSharedLibraryGetLog PLSharingGetLog "
		"PLShouldExcludeLocationWhenSharing PLStoryGetLog PLSyndicationUIGetLog PLUIActionsGetLog PLUIGetLog "
		"PLUserStatusUIGetLog " },
	{ "/System/Library/PrivateFrameworks/UXKit.framework/UXKit",
		"UXBarButtonItem:UXBarItem UXBarItem:NSObject UXCollectionReusableView:NSView "
		"UXCollectionView:NSScrollView UXCollectionViewCell:UXCollectionReusableView "
		"UXCollectionViewFilePromiseProvider:NSFilePromiseProvider UXCollectionViewIndexPathsSet:NSObject "
		"UXCollectionViewLayoutAccessibility:NSAccessibilityElement UXCollectionViewLayoutAttributes:NSObject "
		"UXCollectionViewLayoutSectionAccessibility:NSAccessibilityElement "
		"UXCollectionViewMutableIndexPathsSet:UXCollectionViewIndexPathsSet UXCollectionViewUpdateItem:NSObject "
		"UXDestinationAuxiliaryStore:NSObject UXImageView:UXView UXLabel:UXView "
		"UXNavigationController:UXViewController UXPopoverController:UXViewController "
		"UXSourceController:NSSplitViewController UXTabBarController:UXViewController UXTabBarItem:UXBarItem "
		"UXTabBarItemSegment:NSObject UXView:NSView UXViewController:NSViewController "
		"UXWindowController:NSWindowController _UXContentUnavailableView:UXView ",
		"UXCollectionElementKindSectionHeader UXCollectionViewElementKindSectionFooter "
		"UXCollectionViewElementKindSectionHeader UXSourceControllerForceSelectionKey "
		"UXSourceControllerSenderIdentifierKey UXSourceControllerSkipDestinationRemovalKey "
		"UXTransitionContextFromViewControllerKey UXTransitionContextToViewControllerKey "
		"UXWindowToolbarCenteredItemIdentifier UXEdgeInsetsZero UXNavigationDestinationIsEqualToDestination " },
};
enum { frameworkCount = sizeof(frameworks) / sizeof(frameworks[0]) };

static void *handles[frameworkCount];
static int failures;

static void expect(BOOL right, const char *what)
{
	if (right) return;
	printf("FAIL: %s\n", what);
	failures++;
}

static void *find(const char *name)
{
	for (int i = 0; i < frameworkCount; i++) {
		char wanted[128];
		snprintf(wanted, sizeof(wanted), "%s ", name);
		if (strstr(frameworks[i][2], wanted)) return dlsym(handles[i], name);
	}
	return NULL;
}

static NSArray *words(const char *text)
{
	return [[[NSString stringWithUTF8String:text] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]] componentsSeparatedByString:@" "];
}

static void testNames(int i)
{
	for (NSString *each in words(frameworks[i][1])) {
		if (![each length]) continue;
		NSArray *names = [each componentsSeparatedByString:@":"];
		Class class = (Class)dlsym(handles[i], [[@"OBJC_CLASS_$_" stringByAppendingString:[names objectAtIndex:0]] UTF8String]);
		expect(class && [NSStringFromClass(class_getSuperclass(class)) isEqualToString:[names objectAtIndex:1]], [each UTF8String]);
#ifdef DARLING
		// The classes are stubs here: a message that nobody implements gives nil.
		expect(class && ![class performSelector:@selector(darlingTestMessage)], [each UTF8String]);
#endif
	}
	for (NSString *each in words(frameworks[i][2])) expect(![each length] || dlsym(handles[i], [each UTF8String]), [each UTF8String]);
}

static void testTexts(void)
{
	static const char *const texts[][2] = {
		{ "PFWorkContextWasAddedNotificationName", "PFWorkContextWasAddedNotificationName" },
		{ "PFWorkContextWasRemovedNotificationName", "PFWorkContextWasRemovedNotificationName" },
		{ "PFWorkContextWasUpdatedNotificationName", "PFWorkContextWasUpdatedNotificationName" },
		{ "PLAdjustmentDataBlobKey", "adjustmentData" },
		{ "PLAdjustmentFormatIdentifierKey", "adjustmentFormatIdentifier" },
		{ "PLAdjustmentFormatVersionKey", "adjustmentFormatVersion" },
		{ "PLAdjustmentRenderTypesKey", "adjustmentRenderTypes" },
		{ "UXCollectionElementKindSectionHeader", "UXCollectionViewElementKindSectionHeader" },
		{ "UXCollectionViewElementKindSectionFooter", "UXCollectionViewElementKindSectionFooter" },
		{ "UXCollectionViewElementKindSectionHeader", "UXCollectionViewElementKindSectionHeader" },
		{ "UXSourceControllerForceSelectionKey", "UXSourceControllerForceSelection" },
		{ "UXSourceControllerSenderIdentifierKey", "UXSourceControllerSenderIdentifier" },
		{ "UXSourceControllerSkipDestinationRemovalKey", "UXSourceControllerSkipDestinationRemovalKey" },
		{ "UXTransitionContextFromViewControllerKey", "UXTransitionContextFromViewController" },
		{ "UXTransitionContextToViewControllerKey", "UXTransitionContextToViewController" },
		{ "UXWindowToolbarCenteredItemIdentifier", "UXWindowToolbarCenteredItem" },
	};
	for (int i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++) {
		NSString **text = find(texts[i][0]);
		expect([*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
}

static void testLibraryServices(void)
{
	NSMutableSet *logs = [NSMutableSet set];
	int count = 0;
	for (NSString *each in words(frameworks[1][2])) {
		if (![each hasSuffix:@"GetLog"]) continue;
		os_log_t (*log)(void) = find([each UTF8String]);
		expect(log() && log() == log(), [each UTF8String]);
		[logs addObject:[NSValue valueWithPointer:log()]];
		count++;
	}
	expect(count == 22 && [logs count] == 22, "each log is another one");
	expect(!CALL(BOOL, PLHasInternalUI, void)() && !CALL(BOOL, PLIsLockdownMode, void)(), "device");

	static const char *const settings[][2] = {
		{ "PLSetContentPrivacyEnabled", "PLIsContentPrivacyEnabled" },
		{ "PLSetFeaturedContentAllowed", "PLIsFeaturedContentAllowed" },
		{ "PLSetShouldExcludeLocationWhenSharing", "PLShouldExcludeLocationWhenSharing" },
	};
	for (int i = 0; i < 3; i++) {
		void (*set)(BOOL) = find(settings[i][0]);
		BOOL (*get)(void) = find(settings[i][1]);
		BOOL old = get();
		set(!old);
		BOOL changed = get() == !old;
		set(old);
		expect(changed && get() == old, settings[i][0]);
	}

	BOOL (*exists)(NSString *) = find("PLDoesIndicatorFileExistAtPath");
	NSString *path = [NSTemporaryDirectory() stringByAppendingPathComponent:[[NSUUID UUID] UUIDString]];
	expect(!exists(path), "no indicator file");
	CALL(void, PLMakeIndicatorFileExistAtPath, NSString *)(path);
	expect(exists(path) && [[NSData dataWithContentsOfFile:path] length] == 0, "indicator file");
	[[NSFileManager defaultManager] removeItemAtPath:path error:NULL];

	for (NSString *each in words("PLServicesLocalizedFrameworkString PLServicesLivePortraitLocalizedFrameworkString PLServicesLocalizedFrameworkStringForAssetsd PLServicesSharedLibraryLocalizedFrameworkString"))
		expect([((NSString *(*)(NSString *, NSString *))find([each UTF8String]))(@"no such key", nil) isEqualToString:@"no such key"], [each UTF8String]);
}

static void runLoop(NSTimeInterval seconds)
{
	[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

static void testMainThread(void)
{
	void (*onMain)(dispatch_block_t) = find("pl_dispatch_on_main_queue");
	__block int ran = 0;
	dispatch_block_t block = ^{ ran += [NSThread isMainThread] ? 1 : 100; };
	onMain(block);
	expect(ran == 1, "at once on the main thread");
	dispatch_async(dispatch_get_global_queue(0, 0), ^{ onMain(block); });
	for (int i = 0; i < 50 && ran < 2; i++) runLoop(0.1);
	expect(ran == 2, "from another thread");

	CALL(void, PFMainRunLoopPerformAsync, dispatch_block_t)(block);
	expect(ran == 2, "PFMainRunLoopPerformAsync is not at once");
	for (int i = 0; i < 50 && ran < 3; i++) runLoop(0.1);
	expect(ran == 3, "PFMainRunLoopPerformAsync");

	NSDate *start = [NSDate date];
	CALL(void, PFMainRunLoopPerformAfter, NSTimeInterval, dispatch_block_t)(0.3, block);
	for (int i = 0; i < 100 && ran < 4; i++) runLoop(0.05);
	expect(ran == 4 && -[start timeIntervalSinceNow] >= 0.29, "PFMainRunLoopPerformAfter");
}

static void testOthers(void)
{
	static dispatch_once_t token;
	__block int ran = 0;
	void (*once)(dispatch_once_t *, dispatch_block_t) = find("PF_runOnce");
	for (int i = 0; i < 2; i++) once(&token, ^{ ran++; });
	expect(ran == 1, "PF_runOnce");
	dispatch_time_t (*seconds)(double) = find("pf_dispatch_seconds");
	dispatch_time_t early = dispatch_time(DISPATCH_TIME_NOW, 9 * NSEC_PER_SEC), time = seconds(10);
	expect(time > early && time <= dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC), "pf_dispatch_seconds");
	expect(*(const NSTimeInterval *)find("PFDateRangeStringRepresentationControllerNonExpiringTimeInterval") == -1, "time interval");
	CMTimeRange range = CMTimeRangeMake(CMTimeMake(1, 2), CMTimeMake(3, 1));
	expect([CALL(NSString *, PFCMTimeRangeDescription, CMTimeRange)(range) isEqualToString:@"{{1/2 = 0.500}, {3/1 = 3.000}}"], "PFCMTimeRangeDescription");
	id object = [[NSObject alloc] init];
	expect(CALL(BOOL, UXNavigationDestinationIsEqualToDestination, id, id)(object, object) && CALL(BOOL, UXNavigationDestinationIsEqualToDestination, id, id)(nil, nil), "the same destination");
}

int main(void)
{
	@autoreleasepool {
		for (int i = 0; i < frameworkCount; i++) {
			char path[1024];
			snprintf(path, sizeof(path), ROOT "%s", frameworks[i][0]);
			handles[i] = dlopen(path, RTLD_NOW);
			if (!handles[i]) {
				printf("FAIL: %s\nFAILED\n", dlerror());
				return 1;
			}
			testNames(i);
		}
		// The functions are only called if all names are there.
		if (!failures) testTexts();
		if (!failures) testLibraryServices();
		if (!failures) testMainThread();
		if (!failures) testOthers();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
