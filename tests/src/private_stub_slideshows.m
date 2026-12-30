// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names and functions of the private frameworks Slideshows, PhotoPrintProduct and PhotoLibraryServices that Photos imports, with the results of macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_stub_slideshows.m -framework AppKit

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

#ifndef ROOT
#define ROOT ""
#endif

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/PhotoLibraryServices.framework/PhotoLibraryServices",
		"PLAccountStore:ACAccountStore PLAvalanche:NSObject PLChangeNotificationCenter:NSObject "
		"PLCloudFeedEntry:PLManagedObject PLCompositionHelper:NSObject PLContactStoreUtilitiesWorkaround:NSObject "
		"PLDCFUtilities:NSObject PLDaemonJob:NSObject PLEditSource:NSObject PLImageGeometry:NSObject "
		"PLInternalResource:PLManagedObject PLManagedAsset:PLManagedObject PLManagedObject:NSManagedObject "
		"PLPhotoAnalysisMomentGraphService:NSObject PLPhotoEditPersistenceManager:NSObject "
		"PLPhotoEditRenderer:NSObject PLPhotoLibrary:NSObject PLPhotoSharingHelper:NSObject "
		"PLResourceRecipe:NSObject PLSpotlightDonationUtilities:NSObject "
		"PLTableThumbnailVirtualResource:PLVirtualResource PLUserActivityDaemonJob:PLDaemonJob "
		"PLVideoEditSource:PLEditSource PLVideoTranscoder:NSObject PLVirtualResource:NSObject "
		"PLWarningHelper:NSObject ",
		"PLAccountStoreDidChangeNotification PLCloudCommentsDidChangeNotification "
		"PLForegroundMonitorPhotosBGNotification PLForegroundMonitorPhotosFGNotification "
		"PLNotificationKeepOriginalsChanged PLRecentlyDeletedDurationDays CPLStatusFromPathManager "
		"PLCanEnableSharedStreamsForAccount PLCloudPhotoLibraryKeepOriginalsIsEnabled "
		"PLCloudPhotoLibraryQuotaSizeForAccount PLCPLSetKeepOriginalsEnabled "
		"PLIsCloudPhotoLibraryEnabledForCurrentUser PLIsCloudPhotoLibraryRestricted PLPrettyPrintPList "
		"PLPrimaryAppleAccountCloudStorageInfo PLRequestSizeOfOriginalResourcesForLibrary "
		"PLResourceLocalAvailabilityName PLResourceLocalAvailabilityTargetName PLResourceRemoteAvailabilityName "
		"PLResourceTypeName PLShouldShowSharedLibrarySetting " },
	{ "/System/Library/PrivateFrameworks/PhotoPrintProduct.framework/PhotoPrintProduct",
		"KHAlertManager:NSObject KHCalendarUtility:NSObject KHColor:NSObject KHCommon:NSObject "
		"KHController:NSObject KHDBModel:NSObject KHDBUuidModel:KHDBModel KHEditor:NSObject "
		"KHEditorViewController:UXCollectionViewController KHGridViewController:KHEditorViewController "
		"KHImage:NSObject KHLocalization:NSObject KHModel:KHDBUuidModel "
		"KHPagingViewController:KHEditorViewController KHPhotoFrameGeometry:NSObject "
		"KHPrintsProjectBundleController:NSObject KHProductChooserWorkflowController:NSObject "
		"KHProductSubgroupMenuController:NSObject KHProject:KHModel KHProjectEditor:KHEditor "
		"KHProjectInfo:NSObject KHProjectJournalEntry:KHModel KHProjectLifecycleController:NSObject "
		"KHProjectManager:NSObject KHResourceHydrationOperation:NSBlockOperation "
		"KHSplitViewController:UXViewController KHUXPrintsEditorViewController:KHSplitViewController "
		"KHUXProductFamilyPickerController:UXViewController ",
		"KHProjectCreateMethodEmpty KHProjectCreateParamsMethod KHProjectInvalidCoverNotification "
		"OBJC_METACLASS_$_KHGridViewController OBJC_METACLASS_$_KHPagingViewController "
		"OBJC_METACLASS_$_KHPrintsProjectBundleController OBJC_METACLASS_$_KHProjectEditor "
		"OBJC_METACLASS_$_KHProjectInfo " },
	{ "/System/Library/PrivateFrameworks/Slideshows.framework/Slideshows",
		"MPAnimationPath:NSObject MPAnimationPathKeyframed:MPAnimationPath MPAssetManager:NSObject "
		"MPAuthoringController:NSObject MPDocument:NSDocument MPEffect:NSObject MPEffectManager:NSObject "
		"MPUtilities:NSObject MRMarimbaTextView:NSTextView OFNSViewController:NSViewController "
		"OKMediaItem:NSObject OMSlideshow:NSObject OMSlideshowManager:NSObject OMSlideshowMediaItem:OKMediaItem "
		"OMSlideshowTheme:NSObject OMSlideshowViewController:OFNSViewController OMSynopsisPath:NSObject ",
		"kMPAuthoringSubtitles kMPAuthoringTitleStrings kMPSlideAnimatedCropCenterKey kMPSlideAnimatedCropZoomKey "
		"kOMSlideshowExport60FPSKey kOMSlideshowExportHeightKey kOMSlideshowExportPresetKey "
		"kOMSlideshowExportWidthKey kOMSlideshowSynopsisCollectionGroups kOMSlideshowSynopsisGroupItems "
		"kOMSlideshowSynopsisItemAttachments kOMSlideshowSynopsisItemType kOMSlideshowSynopsisItemValue "
		"OBJC_METACLASS_$_MPDocument OBJC_METACLASS_$_MPEffect OBJC_METACLASS_$_MRMarimbaTextView "
		"OBJC_METACLASS_$_OMSlideshowMediaItem OBJC_METACLASS_$_OMSlideshowViewController " },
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
		{ "PLAccountStoreDidChangeNotification", "PLAccountStoreDidChangeNotification" },
		{ "PLCloudCommentsDidChangeNotification", "PLCloudCommentsDidChangeNotification" },
		{ "KHProjectCreateMethodEmpty", "empty" },
		{ "KHProjectCreateParamsMethod", "method" },
		{ "KHProjectInvalidCoverNotification", "KHProjectInvalidCoverNotification" },
		{ "kMPAuthoringSubtitles", "kMPAuthoringSubtitles" },
		{ "kMPAuthoringTitleStrings", "kMPAuthoringTitleStrings" },
		{ "kMPSlideAnimatedCropCenterKey", "center" },
		{ "kMPSlideAnimatedCropZoomKey", "scale" },
		{ "kOMSlideshowExport60FPSKey", "export60FPS" },
		{ "kOMSlideshowExportHeightKey", "exportHeight" },
		{ "kOMSlideshowExportPresetKey", "exportPreset" },
		{ "kOMSlideshowExportWidthKey", "exportWidth" },
	};
	for (int i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++) {
		NSString **text = find(texts[i][0]);
		expect([*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
}

static void testFunctions(void)
{
	expect(*(const int *)find("PLRecentlyDeletedDurationDays") == 30, "PLRecentlyDeletedDurationDays");
	expect(!((BOOL (*)(void))find("PLIsCloudPhotoLibraryEnabledForCurrentUser"))(), "PLIsCloudPhotoLibraryEnabledForCurrentUser");
	expect(!((BOOL (*)(void))find("PLIsCloudPhotoLibraryRestricted"))(), "PLIsCloudPhotoLibraryRestricted");
	expect(!((BOOL (*)(void))find("PLCloudPhotoLibraryKeepOriginalsIsEnabled"))(), "PLCloudPhotoLibraryKeepOriginalsIsEnabled");
	expect(!((BOOL (*)(id))find("PLCanEnableSharedStreamsForAccount"))(nil), "PLCanEnableSharedStreamsForAccount(nil)");
	NSString *(*print)(id) = find("PLPrettyPrintPList");
	expect([print([NSDictionary dictionaryWithObject:@"b" forKey:@"a"]) length] > 0, "PLPrettyPrintPList");
	static const char *const texts[] = { "PLResourceLocalAvailabilityName", "PLResourceLocalAvailabilityTargetName", "PLResourceRemoteAvailabilityName", "PLResourceTypeName" };
	for (int i = 0; i < 4; i++) expect([((NSString *(*)(NSInteger))find(texts[i]))(1) length] > 0, texts[i]);
	static const char *const variables[] = { "kOMSlideshowSynopsisCollectionGroups", "kOMSlideshowSynopsisGroupItems", "kOMSlideshowSynopsisItemAttachments", "kOMSlideshowSynopsisItemType", "kOMSlideshowSynopsisItemValue" };
	for (int i = 0; i < 5; i++) {
		id *variable = find(variables[i]);
		expect(variable && !*variable, variables[i]);
	}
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
		// The names are only used if all names are there.
		if (!failures) testTexts();
		if (!failures) testFunctions();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
