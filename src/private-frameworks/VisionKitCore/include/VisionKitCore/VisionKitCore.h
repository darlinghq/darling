/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef VISIONKITCORE_H
#define VISIONKITCORE_H

#import <AppKit/AppKit.h>

#ifndef VISIONKITCORE_EXPORT
#define VISIONKITCORE_EXPORT __attribute__((visibility("default")))
#endif

extern VISIONKITCORE_EXPORT NSString * const VKAnalysisDidUpdateNotification;
extern VISIONKITCORE_EXPORT NSString * const VKAnalysisUpdatedTypesKey;
extern VISIONKITCORE_EXPORT NSString * const VKFeedbackMetadataKeyAdditionalDescriptionText;
extern VISIONKITCORE_EXPORT NSString * const VKFeedbackMetadataKeyClientID;
extern VISIONKITCORE_EXPORT NSString * const VKFeedbackMetadataKeyComponentID;
extern VISIONKITCORE_EXPORT NSString * const VKFeedbackMetadataKeyComponentName;
extern VISIONKITCORE_EXPORT NSString * const VKFeedbackMetadataKeyComponentVersion;

/* GUESS from the name: type and value unknown. */
extern VISIONKITCORE_EXPORT const long VKCImageRemoveBackgroundMaxAspectRatio;
extern VISIONKITCORE_EXPORT const long VKCImageRemoveBackgroundMaxLength;
extern VISIONKITCORE_EXPORT const long VKCImageRemoveBackgroundMaxResolution;
extern VISIONKITCORE_EXPORT const long VKCImageRemoveBackgroundMinAspectRatio;
extern VISIONKITCORE_EXPORT const long VKMMininumQuadSideLength;
extern VISIONKITCORE_EXPORT const long VKMMultiplyQuadSideLengthScaler;
extern VISIONKITCORE_EXPORT const long VKMenuTagCopyImage;
extern VISIONKITCORE_EXPORT const long VKMenuTagCopySubject;
extern VISIONKITCORE_EXPORT const long VKMenuTagRecommendedAppItems;
extern VISIONKITCORE_EXPORT const long VKMenuTagShareImage;
extern VISIONKITCORE_EXPORT const long VKMenuTagShareSubject;
extern VISIONKITCORE_EXPORT const long VKMenuTagVSItem;

/* GUESS: presence-only stubs (signatures and behaviors unknown). */
VISIONKITCORE_EXPORT void *VKCDistanceSquared(void), *VKCFlipPoint(void), *VKCNormalizedPointInRect(void),
	*VKCNormalizedSubrectInRect(void), *VKCRectFromNormalizedSubrect(void), *VKMNearlyEqualVKQuads(void),
	*vk_cgImagePropertyOrientationFromVKOrientation(void),
	*vk_cgImageRemoveBackgroundIsValidSize(void),
	*vk_clockwiseRotationsFromUpToMatchOrientation(void), *vk_counterClockwiseRotationsFromUpToMatchOrientation(void),
	*vk_imageOrientationFromTransform(void), *vk_orientationApplyToRectAtPoint(void), *vk_orientationByRotatingLeft(void),
	*vk_orientationByRotatingRight(void), *vk_orientationFromCGImagePropertyOrientation(void),
	*vk_swapLeftAndRightImageOrientation(void), *vk_transformFromImageOrientation(void),
	*vk_transformToImageOrientation(void);

/* The declarations from here to VKC_CLASS follow VisionKitCoreSPI.h in WebKit's published source. */
/* The completion handlers get no image: Darling finds no subject in any image. */
VISIONKITCORE_EXPORT void vk_cgImageRemoveBackground(CGImageRef image, BOOL cropToFit, void (^completion)(CGImageRef image, CGRect cropRect, NSError *error));
VISIONKITCORE_EXPORT void vk_cgImageRemoveBackgroundWithDownsizing(CGImageRef image, BOOL canDownsize, BOOL cropToFit, void (^completion)(CGImageRef image, NSError *error));

VISIONKITCORE_EXPORT @interface VKCRemoveBackgroundRequest : NSObject
{
@private
	CGImageRef _image;
}
- (instancetype)initWithCGImage:(CGImageRef)image;
@property (nonatomic, readonly) CGImageRef CGImage;
@end

@class VKCRemoveBackgroundResult;

VISIONKITCORE_EXPORT @interface VKCRemoveBackgroundRequestHandler : NSObject
- (void)performRequest:(VKCRemoveBackgroundRequest *)request completion:(void (^)(VKCRemoveBackgroundResult *result, NSError *error))completion;
@end

#define VKC_CLASS(Cls, Super) VISIONKITCORE_EXPORT @interface Cls : Super @end
VKC_CLASS(VKCImageAnalyzer, NSObject) VKC_CLASS(VKCImageAnalyzerRequest, NSObject)
VKC_CLASS(VKImageAnalysis, NSObject) VKC_CLASS(VKCImageAnalysis, VKImageAnalysis)
VKC_CLASS(VKCImageAnalysisOverlayView, NSView)
VKC_CLASS(VKAnalysisExecutionDurations, NSObject) VKC_CLASS(VKAnalyticsEvent, NSObject)
VKC_CLASS(VKCFormRegion, NSObject)
VKC_CLASS(VKCImageAnalysisTranslation, NSObject)
VKC_CLASS(VKCImageAnalyzerRequestVIConfiguration, NSObject)
VKC_CLASS(VKCRemoveBackgroundResult, NSObject) VKC_CLASS(VKCTextRecognitionResult, NSObject)
VKC_CLASS(VKCTranslatedParagraph, NSObject) VKC_CLASS(VKCVisualSearchResultInfo, NSObject)
VKC_CLASS(VKFeedbackAttachment, NSObject) VKC_CLASS(VKFeedbackProvider, NSObject)
VKC_CLASS(VKQuad, NSObject) VKC_CLASS(VKWKDataDetectorInfo, NSObject) VKC_CLASS(VKWKTextInfo, NSObject)
VKC_CLASS(VKAnalyticsAnalyzerEvent, VKAnalyticsEvent) VKC_CLASS(VKAnalyticsDDEvent, VKAnalyticsEvent)
VKC_CLASS(VKAnalyticsDataScannerEvent, VKAnalyticsEvent) VKC_CLASS(VKAnalyticsInteractionEvent, VKAnalyticsEvent)
VKC_CLASS(VKAnalyticsMRCEvent, VKAnalyticsEvent) VKC_CLASS(VKAnalyticsQuickActionEvent, VKAnalyticsEvent)
VKC_CLASS(VKAnalyticsSubjectEvent, VKAnalyticsEvent) VKC_CLASS(VKAnalyticsTextEvent, VKAnalyticsEvent)
VKC_CLASS(VKAnalyticsVisualSearchEvent, VKAnalyticsEvent) 
VKC_CLASS(VKImageAnalysisOverlayView, VKCImageAnalysisOverlayView) VKC_CLASS(VKImageAnalyzer, VKCImageAnalyzer)
VKC_CLASS(VKImageAnalyzerRequest, VKCImageAnalyzerRequest) VKC_CLASS(VKWKLineInfo, VKWKTextInfo)

#endif
