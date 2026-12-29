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
typedef int32_t VKImageAnalysisRequestID;
typedef NSUInteger VKAnalysisTypes;
typedef NSUInteger VKImageAnalysisInteractionTypes;

/* The completion handlers get no image: Darling finds no subject in any image. */
VISIONKITCORE_EXPORT void vk_cgImageRemoveBackground(CGImageRef image, BOOL cropToFit, void (^completion)(CGImageRef image, CGRect cropRect, NSError *error));
VISIONKITCORE_EXPORT void vk_cgImageRemoveBackgroundWithDownsizing(CGImageRef image, BOOL canDownsize, BOOL cropToFit, void (^completion)(CGImageRef image, NSError *error));

/* What was found in an image: nothing, as Darling does not recognize text or anything else. */
VISIONKITCORE_EXPORT @interface VKImageAnalysis : NSObject <NSSecureCoding>
{
@private
	BOOL _hasLines;
}
- (BOOL)hasResultsForAnalysisTypes:(VKAnalysisTypes)types;
@property (nonatomic, readonly) NSArray *allLines;
@property (nonatomic, readonly) NSArray *textDataDetectors;
@end

VISIONKITCORE_EXPORT @interface VKCImageAnalysis : VKImageAnalysis
- (NSAttributedString *)_attributedStringForRange:(NSRange)range;
@end

VISIONKITCORE_EXPORT @interface VKCImageAnalyzerRequest : NSObject <NSCopying>
{
@private
	CGImageRef _image;
	NSInteger _orientation;
	VKAnalysisTypes _types;
	NSURL *_imageURL;
	NSURL *_pageURL;
	NSUInteger _imageSource;
}
- (instancetype)initWithCGImage:(CGImageRef)image orientation:(NSInteger)orientation requestType:(VKAnalysisTypes)types;
@property (nonatomic, copy) NSURL *imageURL;
@property (nonatomic, copy) NSURL *pageURL;
@property (nonatomic) NSUInteger imageSource;
@end

VISIONKITCORE_EXPORT @interface VKCImageAnalyzer : NSObject
{
@private
	dispatch_queue_t _callbackQueue;
	NSMutableIndexSet *_running; // the numbers of the requests that have not been cancelled
}
@property (class, nonatomic, readonly) NSArray *supportedRecognitionLanguages;
@property (nonatomic, retain) dispatch_queue_t callbackQueue; // nil: the main queue
- (VKImageAnalysisRequestID)processRequest:(VKCImageAnalyzerRequest *)request progressHandler:(void (^)(double progress))progressHandler
	completionHandler:(void (^)(VKCImageAnalysis *analysis, NSError *error))completionHandler;
- (void)cancelAllRequests;
- (void)cancelRequestID:(VKImageAnalysisRequestID)requestID;
@end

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

/* Lies over an image and makes what an analysis found selectable. It is an empty view as long as nothing is found. */
VISIONKITCORE_EXPORT @interface VKCImageAnalysisOverlayView : NSView
{
@private
	VKCImageAnalysis *_analysis;
	id _delegate; // not retained; zeroed
	VKImageAnalysisInteractionTypes _activeInteractionTypes;
	BOOL _actionInfoLiveTextButtonDisabled;
	BOOL _actionInfoQuickActionsDisabled;
	BOOL _wantsAutomaticContentsRectCalculation;
}
@property (nonatomic, retain) VKCImageAnalysis *analysis;
@property (nonatomic, assign) id delegate;
@property (nonatomic) VKImageAnalysisInteractionTypes activeInteractionTypes;
@property (nonatomic) BOOL actionInfoLiveTextButtonDisabled;
@property (nonatomic) BOOL actionInfoQuickActionsDisabled;
@property (nonatomic) BOOL wantsAutomaticContentsRectCalculation;
- (BOOL)interactableItemExistsAtPoint:(CGPoint)point;
- (void)setActionInfoViewHidden:(BOOL)hidden animated:(BOOL)animated;
@end

#define VKC_CLASS(Cls, Super) VISIONKITCORE_EXPORT @interface Cls : Super @end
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
