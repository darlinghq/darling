// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so nothing is shown.
DARLING_STUB_CLASS(PHActionUIFactory)
DARLING_STUB_CLASS_OF(PHAssetView, NSView)
DARLING_STUB_CLASS(PHPasteboardItemManager)
DARLING_STUB_CLASS_OF(PUVFXFaceLandmarksLayer, CAShapeLayer)
DARLING_STUB_CLASS_OF(PUVFXRetouchOverlay, NSView)

EXPORT NSString *const PHObjectReferenceCookieType = @"PHObjectReferenceCookieType";

// Stubs: the arguments and results are not known. NULL also reads as nil, NO or 0.
#define STUB(name) \
	EXPORT void *name(void) \
	{ \
		NSLog(@"STUB: " #name " does nothing"); \
		return NULL; \
	}
STUB(PULocalizedString)
STUB(PXAppIntentsAddPendingEditsRequestProviderDependency)
