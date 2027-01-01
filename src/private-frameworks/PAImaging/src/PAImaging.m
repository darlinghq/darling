// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// From PhotoImaging
@interface PICompositionController : NSObject
@end

// Stubs: the methods of these classes are not known, so no image is shown or edited.
DARLING_STUB_CLASS(PAAutoCalculatorContext)
DARLING_STUB_CLASS(PAAutoEnhance)
DARLING_STUB_CLASS_OF(PACanvasItemView, NSView)
DARLING_STUB_SUBCLASS(PACompositionEditController, PICompositionController)
DARLING_STUB_CLASS(PAContentTransform)
DARLING_STUB_CLASS(PACropController)
DARLING_STUB_CLASS(PACropInteractionContext)
DARLING_STUB_CLASS(PADescriptionSupport)
DARLING_STUB_CLASS(PAGlobalSettings)
DARLING_STUB_CLASS_OF(PAImageContainerLayer, CALayer)
DARLING_STUB_CLASS_OF(PAItemView, NSView)
DARLING_STUB_SUBCLASS(PAImageItemView, PAItemView)
DARLING_STUB_CLASS(PAItemViewController)
DARLING_STUB_SUBCLASS(PAImageItemViewController, PAItemViewController)
DARLING_STUB_CLASS(PAImageItemViewMode)
DARLING_STUB_SUBCLASS(PAImageItemViewDefaultMode, PAImageItemViewMode)
DARLING_STUB_CLASS(PAImageRenderRequest)
DARLING_STUB_CLASS(PAImageType)
DARLING_STUB_CLASS(PAImaging)
DARLING_STUB_CLASS(PAItemController)
DARLING_STUB_CLASS(PAItemViewConfiguration)
DARLING_STUB_CLASS(PANeutrinoConversionUtility)
DARLING_STUB_CLASS_OF(PANeutrinoImageLayer, CALayer)
DARLING_STUB_CLASS(PAOperationEditController)
DARLING_STUB_CLASS(PAOperationFactory)
DARLING_STUB_CLASS(PAOperationFactoryParameters)
DARLING_STUB_CLASS_OF(PASnapshotLayer, CALayer)
DARLING_STUB_SUBCLASS(PAUnsupportedItemViewController, PAImageItemViewController)
DARLING_STUB_CLASS(PAWhiteBalanceController)

EXPORT NSString *const ImageItemViewControllerDidLoadImageNotificationFinalQualityKey = @"ImageItemViewControllerDidLoadImageNotificationFinalQualityKey";
EXPORT NSString *const ImageItemViewControllerDidLoadImageNotificationName = @"ImageItemViewControllerDidLoadImageNotificationName";
EXPORT NSString *const ImageItemViewControllerDidLoadImageNotificationQualityKey = @"ImageItemViewControllerDidLoadImageNotificationQualityKey";
EXPORT NSString *const ImageItemViewControllerDidUpdateImageNotificationName = @"ImageItemViewControllerDidUpdateImageNotificationName";
EXPORT NSString *const ImageItemViewControllerStatusChangedNotificationName = @"ImageItemViewControllerStatusChangedNotificationName";
EXPORT NSString *const ImageItemViewControllerStatusChangedNotificationStatusKey = @"ImageItemViewControllerStatusChangedNotificationStatusKey";
EXPORT NSString *const kPAImageKeyRender = @"render";
EXPORT NSString *const PAImageItemViewDidChangeDisplayNotification = @"PAImageItemViewDidChangeDisplayNotification";
EXPORT NSString *const PAImageItemViewOldBackingScaleFactorUserInfoKey = @"PAImageItemViewOldBackingScaleFactorUserInfoKey";

EXPORT const NSInteger kPAHistogramDefaultCount = 256;
EXPORT const double kPAHistogramExtendedRange = 2;

EXPORT NSTimeInterval PAAnimationDuration(void)
{
	return 0.25;
}
