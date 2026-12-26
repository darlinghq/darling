/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <VisionKitCore/VisionKitCore.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "VisionKitCore.m must be compiled with MRC (-fno-objc-arc)"
#endif

VISIONKITCORE_EXPORT NSString * const VKAnalysisDidUpdateNotification = @"VKAnalysisDidUpdateNotification";
VISIONKITCORE_EXPORT NSString * const VKAnalysisUpdatedTypesKey = @"updatedTypes";
VISIONKITCORE_EXPORT NSString * const VKFeedbackMetadataKeyAdditionalDescriptionText = @"AdditionalText";
VISIONKITCORE_EXPORT NSString * const VKFeedbackMetadataKeyClientID = @"Client";
VISIONKITCORE_EXPORT NSString * const VKFeedbackMetadataKeyComponentID = @"ComponentID";
VISIONKITCORE_EXPORT NSString * const VKFeedbackMetadataKeyComponentName = @"ComponentName";
VISIONKITCORE_EXPORT NSString * const VKFeedbackMetadataKeyComponentVersion = @"ComponentVersion";

/* GUESS from the name: type and value unknown. */
VISIONKITCORE_EXPORT const long VKCImageRemoveBackgroundMaxAspectRatio = 0;
VISIONKITCORE_EXPORT const long VKCImageRemoveBackgroundMaxLength = 0;
VISIONKITCORE_EXPORT const long VKCImageRemoveBackgroundMaxResolution = 0;
VISIONKITCORE_EXPORT const long VKCImageRemoveBackgroundMinAspectRatio = 0;
VISIONKITCORE_EXPORT const long VKMMininumQuadSideLength = 0;
VISIONKITCORE_EXPORT const long VKMMultiplyQuadSideLengthScaler = 0;
VISIONKITCORE_EXPORT const long VKMenuTagCopyImage = 0;
VISIONKITCORE_EXPORT const long VKMenuTagCopySubject = 0;
VISIONKITCORE_EXPORT const long VKMenuTagRecommendedAppItems = 0;
VISIONKITCORE_EXPORT const long VKMenuTagShareImage = 0;
VISIONKITCORE_EXPORT const long VKMenuTagShareSubject = 0;
VISIONKITCORE_EXPORT const long VKMenuTagVSItem = 0;

/* GUESS: presence-only stubs. The result means nothing to a caller expecting a floating-point or struct return. */
VISIONKITCORE_EXPORT void *VKCDistanceSquared(void) { return NULL; }
VISIONKITCORE_EXPORT void *VKCFlipPoint(void) { return NULL; }
VISIONKITCORE_EXPORT void *VKCNormalizedPointInRect(void) { return NULL; }
VISIONKITCORE_EXPORT void *VKCNormalizedSubrectInRect(void) { return NULL; }
VISIONKITCORE_EXPORT void *VKCRectFromNormalizedSubrect(void) { return NULL; }
VISIONKITCORE_EXPORT void *VKMNearlyEqualVKQuads(void) { return NULL; }
VISIONKITCORE_EXPORT void *vk_cgImagePropertyOrientationFromVKOrientation(void) { return NULL; }
VISIONKITCORE_EXPORT void *vk_cgImageRemoveBackground(void) { return NULL; }
VISIONKITCORE_EXPORT void *vk_cgImageRemoveBackgroundIsValidSize(void) { return NULL; }
VISIONKITCORE_EXPORT void *vk_cgImageRemoveBackgroundWithDownsizing(void) { return NULL; }
VISIONKITCORE_EXPORT void *vk_clockwiseRotationsFromUpToMatchOrientation(void) { return NULL; }
VISIONKITCORE_EXPORT void *vk_counterClockwiseRotationsFromUpToMatchOrientation(void) { return NULL; }
VISIONKITCORE_EXPORT void *vk_imageOrientationFromTransform(void) { return NULL; }
VISIONKITCORE_EXPORT void *vk_orientationApplyToRectAtPoint(void) { return NULL; }
VISIONKITCORE_EXPORT void *vk_orientationByRotatingLeft(void) { return NULL; }
VISIONKITCORE_EXPORT void *vk_orientationByRotatingRight(void) { return NULL; }
VISIONKITCORE_EXPORT void *vk_orientationFromCGImagePropertyOrientation(void) { return NULL; }
VISIONKITCORE_EXPORT void *vk_swapLeftAndRightImageOrientation(void) { return NULL; }
VISIONKITCORE_EXPORT void *vk_transformFromImageOrientation(void) { return NULL; }
VISIONKITCORE_EXPORT void *vk_transformToImageOrientation(void) { return NULL; }

/* Stub logging must not change the errno the caller sees. */
static void vkc_forward(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define VKC_FWD_CLASS(Cls) \
	VISIONKITCORE_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv \
	{ \
		vkc_forward(self, inv); \
	} \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv \
	{ \
		vkc_forward(self, inv); \
	} \
	@end

VKC_FWD_CLASS(VKAnalysisExecutionDurations) VKC_FWD_CLASS(VKAnalyticsEvent) VKC_FWD_CLASS(VKCFormRegion)
VKC_FWD_CLASS(VKCImageAnalysisOverlayView) VKC_FWD_CLASS(VKCImageAnalysisTranslation) VKC_FWD_CLASS(VKCImageAnalyzer)
VKC_FWD_CLASS(VKCImageAnalyzerRequest) VKC_FWD_CLASS(VKCImageAnalyzerRequestVIConfiguration)
VKC_FWD_CLASS(VKCRemoveBackgroundRequest) VKC_FWD_CLASS(VKCRemoveBackgroundRequestHandler)
VKC_FWD_CLASS(VKCRemoveBackgroundResult) VKC_FWD_CLASS(VKCTextRecognitionResult) VKC_FWD_CLASS(VKCTranslatedParagraph)
VKC_FWD_CLASS(VKCVisualSearchResultInfo) VKC_FWD_CLASS(VKFeedbackAttachment) VKC_FWD_CLASS(VKFeedbackProvider)
VKC_FWD_CLASS(VKImageAnalysis) VKC_FWD_CLASS(VKQuad) VKC_FWD_CLASS(VKWKDataDetectorInfo) VKC_FWD_CLASS(VKWKTextInfo)
VKC_FWD_CLASS(VKAnalyticsAnalyzerEvent) VKC_FWD_CLASS(VKAnalyticsDDEvent) VKC_FWD_CLASS(VKAnalyticsDataScannerEvent)
VKC_FWD_CLASS(VKAnalyticsInteractionEvent) VKC_FWD_CLASS(VKAnalyticsMRCEvent) VKC_FWD_CLASS(VKAnalyticsQuickActionEvent)
VKC_FWD_CLASS(VKAnalyticsSubjectEvent) VKC_FWD_CLASS(VKAnalyticsTextEvent) VKC_FWD_CLASS(VKAnalyticsVisualSearchEvent)
VKC_FWD_CLASS(VKCImageAnalysis) VKC_FWD_CLASS(VKImageAnalysisOverlayView) VKC_FWD_CLASS(VKImageAnalyzer)
VKC_FWD_CLASS(VKImageAnalyzerRequest) VKC_FWD_CLASS(VKWKLineInfo)
