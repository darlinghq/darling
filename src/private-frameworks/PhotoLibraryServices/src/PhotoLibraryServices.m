// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Accounts/Accounts.h>
#import <CoreData/CoreData.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so no photo library is opened or changed.
DARLING_STUB_CLASS_OF(PLAccountStore, ACAccountStore)
DARLING_STUB_CLASS(PLAvalanche)
DARLING_STUB_CLASS(PLChangeNotificationCenter)
DARLING_STUB_CLASS_OF(PLManagedObject, NSManagedObject)
DARLING_STUB_SUBCLASS(PLCloudFeedEntry, PLManagedObject)
DARLING_STUB_CLASS(PLCompositionHelper)
DARLING_STUB_CLASS(PLContactStoreUtilitiesWorkaround)
DARLING_STUB_CLASS(PLDCFUtilities)
DARLING_STUB_CLASS(PLDaemonJob)
DARLING_STUB_CLASS(PLEditSource)
DARLING_STUB_CLASS(PLImageGeometry)
DARLING_STUB_SUBCLASS(PLInternalResource, PLManagedObject)
DARLING_STUB_SUBCLASS(PLManagedAsset, PLManagedObject)
DARLING_STUB_CLASS(PLPhotoAnalysisMomentGraphService)
DARLING_STUB_CLASS(PLPhotoEditPersistenceManager)
DARLING_STUB_CLASS(PLPhotoEditRenderer)
DARLING_STUB_CLASS(PLPhotoLibrary)
DARLING_STUB_CLASS(PLPhotoSharingHelper)
DARLING_STUB_CLASS(PLResourceRecipe)
DARLING_STUB_CLASS(PLSpotlightDonationUtilities)
DARLING_STUB_CLASS(PLVirtualResource)
DARLING_STUB_SUBCLASS(PLTableThumbnailVirtualResource, PLVirtualResource)
DARLING_STUB_SUBCLASS(PLUserActivityDaemonJob, PLDaemonJob)
DARLING_STUB_SUBCLASS(PLVideoEditSource, PLEditSource)
DARLING_STUB_CLASS(PLVideoTranscoder)
DARLING_STUB_CLASS(PLWarningHelper)

EXPORT NSString *const PLAccountStoreDidChangeNotification = @"PLAccountStoreDidChangeNotification";
EXPORT NSString *const PLCloudCommentsDidChangeNotification = @"PLCloudCommentsDidChangeNotification";

// GUESS: the text is the name. On macOS it is another one.
EXPORT NSString *const PLForegroundMonitorPhotosBGNotification = @"PLForegroundMonitorPhotosBGNotification";
EXPORT NSString *const PLForegroundMonitorPhotosFGNotification = @"PLForegroundMonitorPhotosFGNotification";
EXPORT NSString *const PLNotificationKeepOriginalsChanged = @"PLNotificationKeepOriginalsChanged";

// GUESS: the type.
EXPORT const NSInteger PLRecentlyDeletedDurationDays = 30;

// There is no iCloud account.
// GUESS: the functions without an argument here have none on macOS either.
EXPORT BOOL PLIsCloudPhotoLibraryEnabledForCurrentUser(void)
{
	return NO;
}

EXPORT BOOL PLIsCloudPhotoLibraryRestricted(void)
{
	return NO;
}

EXPORT BOOL PLCloudPhotoLibraryKeepOriginalsIsEnabled(void)
{
	return NO;
}

EXPORT BOOL PLCanEnableSharedStreamsForAccount(id account)
{
	return NO;
}

// GUESS: a text for people to read. The one of macOS has another form.
EXPORT NSString *PLPrettyPrintPList(id propertyList)
{
	return [propertyList description];
}

// macOS has a word for each known number. The words are not known, so these functions give the number.
// GUESS: the width of the argument.
#define NUMBER_AS_TEXT(name) \
	EXPORT NSString *name(NSInteger number) \
	{ \
		return [NSString stringWithFormat:@"%ld", (long)number]; \
	}
NUMBER_AS_TEXT(PLResourceLocalAvailabilityName)
NUMBER_AS_TEXT(PLResourceLocalAvailabilityTargetName)
NUMBER_AS_TEXT(PLResourceRemoteAvailabilityName)
NUMBER_AS_TEXT(PLResourceTypeName)

// If one of these takes a completion handler or a pointer for a result, it does not call or write it.
// Stubs: the arguments and results are not known. NULL also reads as nil, NO or 0.
#define STUB(name) \
	EXPORT void *name(void) \
	{ \
		NSLog(@"STUB: " #name " does nothing"); \
		return NULL; \
	}
STUB(CPLStatusFromPathManager)
STUB(PLCPLSetKeepOriginalsEnabled)
STUB(PLCloudPhotoLibraryQuotaSizeForAccount)
STUB(PLPrimaryAppleAccountCloudStorageInfo)
STUB(PLRequestSizeOfOriginalResourcesForLibrary)
STUB(PLShouldShowSharedLibrarySetting)
