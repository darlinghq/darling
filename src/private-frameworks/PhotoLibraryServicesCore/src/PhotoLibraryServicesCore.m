// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>
#include <errno.h>
#include <fcntl.h>
#include <os/log.h>
#include <string.h>
#include <unistd.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known.
DARLING_STUB_CLASS(PLDiskController)
DARLING_STUB_CLASS(PLFileSystemCapabilities)
DARLING_STUB_CLASS(PLFileUtilities)
DARLING_STUB_CLASS(PLImageFormat)
DARLING_STUB_CLASS(PLLibraryMigrationMessageTracer)
DARLING_STUB_CLASS(PLPhotoLibraryPathManager)

EXPORT NSString *const PLAdjustmentDataBlobKey = @"adjustmentData";
EXPORT NSString *const PLAdjustmentFormatIdentifierKey = @"adjustmentFormatIdentifier";
EXPORT NSString *const PLAdjustmentFormatVersionKey = @"adjustmentFormatVersion";
EXPORT NSString *const PLAdjustmentRenderTypesKey = @"adjustmentRenderTypes";

// Each function has a log of its own. GUESS: the subsystem and the categories.
#define LOG(name) \
	EXPORT os_log_t PL##name##GetLog(void) \
	{ \
		return os_log_create("com.apple.photos", #name); \
	}
LOG(AppIntentsExecution)
LOG(ContentPrivacyUI)
LOG(CuratedLibrary)
LOG(DuplicateDetection)
LOG(GridZero)
LOG(Memories)
LOG(OneUp)
LOG(PPT)
LOG(People)
LOG(PhotoEdit)
LOG(PhotoSharing)
LOG(PhotosSearch)
LOG(Preferences)
LOG(SearchUISpotlight)
LOG(SharedAlbums)
LOG(SharedLibrary)
LOG(Sharing)
LOG(Story)
LOG(SyndicationUI)
LOG(UIActions)
LOG(UI)
LOG(UserStatusUI)

EXPORT BOOL PLHasInternalUI(void)
{
	return NO;
}

EXPORT BOOL PLIsLockdownMode(void)
{
	return NO;
}

EXPORT BOOL PLDebugEnableCoreDataMultithreadedAsserts(void)
{
	return NO;
}

// There is no server for it here. On macOS the answer was YES.
EXPORT BOOL PLDeviceSupportsEnhancedVisualSearch(void)
{
	return NO;
}

// Three settings of the user. GUESS: they are kept in a preferences file of Darling, not where macOS keeps them.
#define SETTINGS CFSTR("org.darlinghq.PhotoLibraryServicesCore")

static BOOL setting(CFStringRef key, BOOL standard)
{
	Boolean exists = false, value = CFPreferencesGetAppBooleanValue(key, SETTINGS, &exists);
	return exists ? value : standard;
}

static void setSetting(CFStringRef key, BOOL value)
{
	CFPreferencesSetAppValue(key, value ? kCFBooleanTrue : kCFBooleanFalse, SETTINGS);
	if (!CFPreferencesAppSynchronize(SETTINGS)) NSLog(@"PhotoLibraryServicesCore: the setting %@ was not saved", key);
}

EXPORT BOOL PLIsContentPrivacyEnabled(void)
{
	return setting(CFSTR("ContentPrivacyEnabled"), YES);
}

EXPORT void PLSetContentPrivacyEnabled(BOOL enabled)
{
	setSetting(CFSTR("ContentPrivacyEnabled"), enabled);
}

EXPORT BOOL PLIsFeaturedContentAllowed(void)
{
	return setting(CFSTR("FeaturedContentAllowed"), YES);
}

EXPORT void PLSetFeaturedContentAllowed(BOOL allowed)
{
	setSetting(CFSTR("FeaturedContentAllowed"), allowed);
}

EXPORT BOOL PLShouldExcludeLocationWhenSharing(void)
{
	return setting(CFSTR("ExcludeLocationWhenSharing"), NO);
}

EXPORT void PLSetShouldExcludeLocationWhenSharing(BOOL exclude)
{
	setSetting(CFSTR("ExcludeLocationWhenSharing"), exclude);
}

// At once on the main thread, later from any other one
EXPORT void pl_dispatch_on_main_queue(dispatch_block_t block)
{
	if ([NSThread isMainThread]) block();
	else dispatch_async(dispatch_get_main_queue(), block);
}

// An indicator file is an empty file.
EXPORT BOOL PLDoesIndicatorFileExistAtPath(NSString *path)
{
	return [[NSFileManager defaultManager] fileExistsAtPath:path];
}

// GUESS: no result
EXPORT void PLMakeIndicatorFileExistAtPath(NSString *path)
{
	int file = open([path fileSystemRepresentation], O_WRONLY | O_CREAT, 0644);
	if (file < 0) NSLog(@"PLMakeIndicatorFileExistAtPath: %s", strerror(errno));
	else close(file);
}

// There are no translations here, so the key is the text. macOS does the same for a key that it does not know.
// GUESS: the second argument
#define TRANSLATE(name) \
	EXPORT NSString *name(NSString *key, NSString *comment) \
	{ \
		return key; \
	}
TRANSLATE(PLServicesLocalizedFrameworkString)
TRANSLATE(PLServicesLivePortraitLocalizedFrameworkString)
TRANSLATE(PLServicesLocalizedFrameworkStringForAssetsd)
TRANSLATE(PLServicesSharedLibraryLocalizedFrameworkString)

// Stubs: the arguments and results are not known.
#define STUB(name) \
	EXPORT void *name(void) \
	{ \
		NSLog(@"STUB: " #name " returns nothing"); \
		return NULL; \
	}
STUB(PLGetSandboxExtensionToken)
STUB(PLLocalizedCountDescription)
STUB(PLLocalizedKeyForAssetType)
