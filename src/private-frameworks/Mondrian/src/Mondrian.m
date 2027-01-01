// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <AppKit/AppKit.h>
#include <os/log.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// From UXKit
@interface UXCollectionReusableView : NSView
@end
@interface UXCollectionViewCell : UXCollectionReusableView
@end
@interface UXCollectionViewLayout : NSObject
@end

// Stubs: the methods of these classes are not known, so the views are empty.
DARLING_STUB_CLASS_OF(MOAssetsView, NSView)
DARLING_STUB_CLASS(MOLRUCache)
DARLING_STUB_CLASS(MOLiveUpdateController)
DARLING_STUB_CLASS(MOMediaSection)
DARLING_STUB_CLASS_OF(MOMediaView, NSView)
DARLING_STUB_SUBCLASS(MOMediaViewCell, UXCollectionViewCell)
DARLING_STUB_SUBCLASS(MOMediaViewDefaultCell, MOMediaViewCell)
DARLING_STUB_SUBCLASS(MOMediaViewLayout, UXCollectionViewLayout)
DARLING_STUB_SUBCLASS(MOMediaViewSupplementary, UXCollectionReusableView)
DARLING_STUB_CLASS_OF(MONSOperation, NSOperation)
DARLING_STUB_SUBCLASS(MOPhotosMomentCaptionCell, MOMediaViewDefaultCell)
DARLING_STUB_CLASS_OF(MOPhotosScroller, NSScroller)
DARLING_STUB_SUBCLASS(MOPhotosSupplementaryFooter, MOMediaViewSupplementary)
DARLING_STUB_CLASS(MOPhotosSupplementaryFooterInfo)
DARLING_STUB_SUBCLASS(MOPhotosSupplementaryHeader, MOMediaViewSupplementary)

EXPORT NSString *const MOMediaViewCellDefaultReuseIdentifier = @"MOMediaViewCellDefaultReuseIdentifier";
EXPORT NSString *const MOMediaViewSupplementaryViewSectionFooterDefaultReuseIdentifier = @"MOMediaViewSupplementaryViewSectionFooterDefaultReuseIdentifier";
EXPORT NSString *const MOPhotosMomentsViewElementKindMainFooter = @"MOPhotosMomentsViewElementKindMainFooter";
EXPORT NSString *const MOPhotosMomentsViewElementKindMainHeader = @"MOPhotosMomentsViewElementKindMainHeader";

// The application uses the instance variable of this class directly.
__attribute__((visibility("default")))
@interface MOMediaItem : NSObject
{
	NSURL *_url; // GUESS: the type
}
@end

@implementation MOMediaItem

- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector);
}

- (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector);
}

+ (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}

@end

typedef struct { int width, height; } MOGridSize;
typedef struct { int x, y; } MOGridLocation;
typedef struct { MOGridLocation location; MOGridSize size; } MOGridRect;

EXPORT const MOGridLocation MOGridLocationZero = { 0, 0 };
EXPORT const MOGridSize MOGridSizeUnit = { 1, 1 };
EXPORT const MOGridRect MOGridRectInvalid = { { -1, -1 }, { 0, 0 } };
EXPORT const NSInteger kMOMediaItemThumbnailResolutionLow = 64;
EXPORT const NSInteger kMOMediaItemThumbnailResolutionNatural = -1;
EXPORT const double kRecommendedVisibleContentPreparationWaitDelay = 0.3;

// Cells of a grid for a picture with this ratio of width to height.
// GUESS: the exact limits. Measured in steps of 0.005.
EXPORT MOGridSize MOGridSizeForAspectRatio(double ratio)
{
	if (ratio > 2.9) return (MOGridSize){ 3, 1 };
	if (ratio > 1.9) return (MOGridSize){ 2, 1 };
	if (ratio < 1 / 2.9) return (MOGridSize){ 1, 3 };
	if (ratio < 1 / 1.9) return (MOGridSize){ 1, 2 };
	return (MOGridSize){ 1, 1 };
}

EXPORT NSString *NSStringFromMOGridSize(MOGridSize size)
{
	return [NSString stringWithFormat:@"%dx%d", size.width, size.height];
}

EXPORT CGRect MORectWithAspectRatioCenteredInsideRect(double ratio, CGRect rect)
{
	CGFloat width = rect.size.width, height = rect.size.height;
	if (width > height * ratio) width = height * ratio;
	else height = width / ratio;
	return CGRectMake(rect.origin.x + (rect.size.width - width) / 2, rect.origin.y + (rect.size.height - height) / 2, width, height);
}

// GUESS: the names of the log are our own.
EXPORT os_log_t MOGetLog(void)
{
	return os_log_create("org.darlinghq.Mondrian", "default");
}

// Stubs: the arguments and results are not known. NULL also reads as nil, NO or 0.
#define STUB(name) \
	EXPORT void *name(void) \
	{ \
		NSLog(@"STUB: " #name " does nothing"); \
		return NULL; \
	}
STUB(MOAssetsViewCustomStyleCellRegistration)
STUB(MOAssetsViewCustomStyleDefaultCellRegistration)
STUB(MOAssetsViewCustomStyleFooterViewRegistration)
STUB(MOAssetsViewCustomStyleHeaderViewRegistration)
STUB(MOAssetsViewCustomStyleSupplementaryViewRegistration)
STUB(MOGridRectGetEdge)
STUB(MOGridSlotConsumerConsumeSlots)
STUB(MOGridSlotConsumerCreate)
STUB(MOGridSlotConsumerDispose)
STUB(MOGridSlotConsumerReset)
