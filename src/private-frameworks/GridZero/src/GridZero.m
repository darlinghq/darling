// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// From Tungsten
@interface PXGHitTestResult : NSObject
@end

// Stubs: the methods of these classes are not known, so the photo grid shows nothing.
DARLING_STUB_CLASS(PXAssetImageContainer)
DARLING_STUB_SUBCLASS(PXCuratedLibraryHitTestResult, PXGHitTestResult)
DARLING_STUB_CLASS(PXGridInlinePlaybackController)
DARLING_STUB_CLASS(PXGridInlinePlaybackRecord)
DARLING_STUB_CLASS(PXPhotosContentController)
DARLING_STUB_CLASS(PXPhotosGridFloatingHeaderSnapshot)
DARLING_STUB_CLASS(PXPhotosGridSettings)
DARLING_STUB_CLASS(PXPhotosViewConfiguration)

EXPORT NSString *const PXPhotosGridActionSetAllLibrariesFilter = @"PXPhotosGridActionSetAllLibrariesFilter";
EXPORT NSString *const PXPhotosGridActionSetPersonalLibraryFilter = @"PXPhotosGridActionSetPersonalLibraryFilter";
EXPORT NSString *const PXPhotosGridActionSetSharedLibraryFilter = @"PXPhotosGridActionSetSharedLibraryFilter";
EXPORT NSString *const PXPhotosGridActionToggleAspectFit = @"PXPhotosGridActionToggleAspectFit";
EXPORT NSString *const PXPhotosGridActionToggleIncludeOthersInSocialGroupAssetsFilter = @"PXPhotosGridActionToggleIncludeOthersInSocialGroupAssetsFilter";
EXPORT NSString *const PXPhotosGridActionToggleIncludeScreenshotsFilter = @"PXPhotosGridActionToggleIncludeScreenshotsFilter";
EXPORT NSString *const PXPhotosGridActionZoomIn = @"PXPhotosGridActionZoomIn";
EXPORT NSString *const PXPhotosGridActionZoomOut = @"PXPhotosGridActionZoomOut";

// Stubs: the arguments and results are not known. NULL also reads as nil, NO or 0.
#define STUB(name) \
	EXPORT void *name(void) \
	{ \
		NSLog(@"STUB: " #name " does nothing"); \
		return NULL; \
	}
STUB(PXCuratedLibraryZoomLevelDescription)
STUB(PXRegionOfInterestForAssetReference)
