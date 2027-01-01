// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <AppKit/AppKit.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so nothing is drawn.
DARLING_STUB_CLASS(PXGAnimator)
DARLING_STUB_CLASS_OF(PXGBasicAXGroup, NSAccessibilityElement)
DARLING_STUB_CLASS(PXGTextureProvider)
DARLING_STUB_SUBCLASS(PXGCGImageTextureProvider, PXGTextureProvider)
DARLING_STUB_CLASS(PXGDecorationReference)
DARLING_STUB_SUBCLASS(PXGDecorationTextureProvider, PXGCGImageTextureProvider)
DARLING_STUB_CLASS(PXGHitTestResult)
DARLING_STUB_CLASS_OF(PXGReusableAXInfo, NSAccessibilityElement)
DARLING_STUB_CLASS_OF(PXGView, NSView)
DARLING_STUB_CLASS(PXGViewMouseSession)

// Stub. GUESS: the result is a rectangle.
EXPORT CGRect PXGAXElementResolvedFrameInContentCoordinateSpace(void)
{
	NSLog(@"STUB: PXGAXElementResolvedFrameInContentCoordinateSpace gives an empty rectangle");
	return CGRectZero;
}

// Stubs: the arguments and results are not known. NULL also reads as nil, NO or 0.
#define STUB(name) \
	EXPORT void *name(void) \
	{ \
		NSLog(@"STUB: " #name " does nothing"); \
		return NULL; \
	}
STUB(PXGAXGetElementForUserInfo)
STUB(PXGAXGetToAssetCollectionReferenceForUserInfo)
