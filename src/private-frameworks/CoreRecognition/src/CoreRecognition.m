/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CoreRecognition/CoreRecognition.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CoreRecognition.m must be compiled with MRC (-fno-objc-arc)"
#endif

CORERECOGNITION_EXPORT NSString * const CRCameraReaderErrorDomain = @"Core Recognition Error Domain";
CORERECOGNITION_EXPORT NSString * const CRCameraReaderIDCardCapturePathAutomatic = @"CRCameraReaderIDCardCapturePathAutomatic";
CORERECOGNITION_EXPORT NSString * const CRCameraReaderIDCardCapturePathFallback = @"CRCameraReaderIDCardCapturePathFallback";
CORERECOGNITION_EXPORT NSString * const CRCodeRedeemerErrorDomain = @"Core Recognition Error Domain";
CORERECOGNITION_EXPORT NSString * const CRCodeRedeemerInfoCodeKey = @"Code";
CORERECOGNITION_EXPORT NSString * const CRCodeRedeemerInfoErrorKey = @"Error";
CORERECOGNITION_EXPORT NSString * const CRCodeRedeemerInfoStatsKey = @"Stats";
CORERECOGNITION_EXPORT NSString * const CRInsightsCardImageCutBufferKey = @"CRInsightsCardImageCutBufferKey";
CORERECOGNITION_EXPORT NSString * const CRInsightsCardImageCutEmbossedBufferKey = @"CRInsightsCardImageCutEmbossedBufferKey";
CORERECOGNITION_EXPORT NSString * const CRInsightsCardImageFixedCutLandscape = @"CRInsightsCardImageFixedCutLandscape";
CORERECOGNITION_EXPORT NSString * const CRInsightsCardImageFreeformLandscape = @"CRInsightsCardImageFreeformLandscape";
CORERECOGNITION_EXPORT NSString * const CRInsightsCardImageFreeformLandscapeInverted = @"CRInsightsCardImageFreeformLandscapeInverted";
CORERECOGNITION_EXPORT NSString * const CRInsightsCardImageFreeformPortrait = @"CRInsightsCardImageFreeformPortrait";
CORERECOGNITION_EXPORT NSString * const CRInsightsCardPointsKey = @"boxPoints";
CORERECOGNITION_EXPORT NSString * const CRInsightsCardholderNameKey = @"cardholderName";
CORERECOGNITION_EXPORT NSString * const CRInsightsCodeKey = @"code";
CORERECOGNITION_EXPORT NSString * const CRInsightsContextImageOrientation = @"CRInsightsContextImageOrientation";
CORERECOGNITION_EXPORT NSString * const CRInsightsContextImageOrientationLandscape = @"CRInsightsContextImageOrientationLandscape";
CORERECOGNITION_EXPORT NSString * const CRInsightsContextImageOrientationLandscapeInverted = @"CRInsightsContextImageOrientationLandscapeInverted";
CORERECOGNITION_EXPORT NSString * const CRInsightsContextImageOrientationPortrait = @"CRInsightsContextImageOrientationPortrait";
CORERECOGNITION_EXPORT NSString * const CRInsightsContextImageOrientationPortraitInverted = @"CRInsightsContextImageOrientationPortraitInverted";
CORERECOGNITION_EXPORT NSString * const CRInsightsContextImagePath = @"CRInsightsContextImagePath";
CORERECOGNITION_EXPORT NSString * const CRInsightsContextImagePathFixedCut = @"CRInsightsContextImagePathFixedCut";
CORERECOGNITION_EXPORT NSString * const CRInsightsContextImagePathFreeform = @"CRInsightsContextImagePathFreeform";
CORERECOGNITION_EXPORT NSString * const CRInsightsContextRecognitionTextFeature = @"CRInsightsContextRecognitionTextFeature";
CORERECOGNITION_EXPORT NSString * const CRInsightsContextRecognitionTextFeatureGroup = @"CRInsightsContextRecognitionTextFeatureGroup";
CORERECOGNITION_EXPORT NSString * const CRInsightsDateResultsKey = @"expDateResults";
CORERECOGNITION_EXPORT NSString * const CRInsightsEmbossedRegionsExpirationDate = @"CRInsightsEmbossedRegionsExpirationDate";
CORERECOGNITION_EXPORT NSString * const CRInsightsEmbossedRegionsName = @"CRInsightsEmbossedRegionsName";
CORERECOGNITION_EXPORT NSString * const CRInsightsEmbossedRegionsNumber = @"CRInsightsEmbossedRegionsNumber";
CORERECOGNITION_EXPORT NSString * const CRInsightsEmbossedResultsFixedCutLandscape = @"CRInsightsEmbossedResultsFixedCutLandscape";
CORERECOGNITION_EXPORT NSString * const CRInsightsEmbossedResultsFreeformLandscape = @"CRInsightsEmbossedResultsFreeformLandscape";
CORERECOGNITION_EXPORT NSString * const CRInsightsEmbossedResultsFreeformLandscapeInverted = @"CRInsightsEmbossedResultsFreeformLandscapeInverted";
CORERECOGNITION_EXPORT NSString * const CRInsightsEndToEndTimeKey = @"endToEndTime";
CORERECOGNITION_EXPORT NSString * const CRInsightsExpirationKey = @"expirationDate";
CORERECOGNITION_EXPORT NSString * const CRInsightsNameResultsKey = @"nameResults";
CORERECOGNITION_EXPORT NSString * const CRInsightsNumberResultsKey = @"numberResults";
CORERECOGNITION_EXPORT NSString * const CRInsightsPerFrameTimeKey = @"perFrameTime";
CORERECOGNITION_EXPORT NSString * const CRInsightsRecognitionResultForExpDateEmbossed = @"CRInsightsRecognitionResultForExpDateEmbossed";
CORERECOGNITION_EXPORT NSString * const CRInsightsRecognitionResultForNameEmbossed = @"CRInsightsRecognitionResultForNameEmbossed";
CORERECOGNITION_EXPORT NSString * const CRInsightsRecognitionResultForNumberEmbossed = @"CRInsightsRecognitionResultForNumberEmbossed";
CORERECOGNITION_EXPORT NSString * const CRInsightsRecognitionResultsForRegion = @"CRInsightsRecognitionResultsForRegion";
CORERECOGNITION_EXPORT NSString * const CRInsightsReferenceExpirationKey = @"referenceExpirationDate";
CORERECOGNITION_EXPORT NSString * const CRInsightsTextDetectorRegionsFixedCutLandscape = @"CRInsightsTextDetectorRegionsFixedCutLandscape";
CORERECOGNITION_EXPORT NSString * const CRInsightsTextDetectorRegionsFreeformLandscape = @"CRInsightsTextDetectorRegionsFreeformLandscape";
CORERECOGNITION_EXPORT NSString * const CRInsightsTextDetectorRegionsFreeformLandscapeInverted = @"CRInsightsTextDetectorRegionsFreeformLandscapeInverted";
CORERECOGNITION_EXPORT NSString * const CRInsightsTextDetectorRegionsFreeformPortrait = @"CRInsightsTextDetectorRegionsFreeformPortrait";
CORERECOGNITION_EXPORT NSString * const CRInsightsTextDetectorResultsFixedCutLandscape = @"CRInsightsTextDetectorResultsFixedCutLandscape";
CORERECOGNITION_EXPORT NSString * const CRInsightsTextDetectorResultsFreeformLandscape = @"CRInsightsTextDetectorResultsFreeformLandscape";
CORERECOGNITION_EXPORT NSString * const CRInsightsTextDetectorResultsFreeformLandscapeInverted = @"CRInsightsTextDetectorResultsFreeformLandscapeInverted";
CORERECOGNITION_EXPORT NSString * const CRInsightsTextDetectorResultsFreeformPortrait = @"CRInsightsTextDetectorResultsFreeformPortrait";
CORERECOGNITION_EXPORT NSString * const CRInsightsTextFeatureRecognitionTime = @"CRInsightsTextFeatureRecognitionTime";
CORERECOGNITION_EXPORT NSString * const CRInsightsTotalRecognitionTimeCountKey = @"recognitionTimeCount";
CORERECOGNITION_EXPORT NSString * const CRInsightsTotalRecognitionTimeKey = @"recognitionTime";
CORERECOGNITION_EXPORT NSString * const CROutputTypeCameraText = @"CROutputTypeCameraText";
CORERECOGNITION_EXPORT NSString * const CROutputTypeCreditCardCardholderName = @"CROutputTypeCreditCardName";
CORERECOGNITION_EXPORT NSString * const CROutputTypeCreditCardExpirationDate = @"CRCameraReaderCreditCardExpirationDate";
CORERECOGNITION_EXPORT NSString * const CROutputTypeCreditCardNumber = @"CROutputTypeCreditCardNumber";
CORERECOGNITION_EXPORT NSString * const CROutputTypeHomeKitCode = @"CROutputTypeHomeKitCode";
CORERECOGNITION_EXPORT NSString * const CROutputTypeIDCardBack = @"CROutputTypeIDCardBack";
CORERECOGNITION_EXPORT NSString * const CROutputTypeIDCardFront = @"CROutputTypeIDCardFront";
CORERECOGNITION_EXPORT NSString * const CROutputTypeQRCode = @"CROutputTypeQRCode";
CORERECOGNITION_EXPORT NSString * const kCRMLModelArrayResultKey = @"arrayResult";
CORERECOGNITION_EXPORT NSString * const kCROverrideCaptureSessionManager = @"kCROverrideCaptureSessionManager";
CORERECOGNITION_EXPORT NSString * const kCROverrideRegionsFixedCutLandscape = @"kCROverrideRegionsFixedCutLandscape";
CORERECOGNITION_EXPORT NSString * const kCROverrideRegionsFreeformLandscape = @"kCROverrideRegionsFreeformLandscape";
CORERECOGNITION_EXPORT NSString * const kCROverrideRegionsFreeformLandscapeInverted = @"kCROverrideRegionsFreeformLandscapeInverted";
CORERECOGNITION_EXPORT NSString * const kCROverrideRegionsFreeformPortrait = @"kCROverrideRegionsFreeformPortrait";
CORERECOGNITION_EXPORT NSString * const kCROverrideShouldRunEmbossedPath = @"kCROverrideShouldRunEmbossedPath";
CORERECOGNITION_EXPORT NSString * const kCROverrideShouldRunFixedCutPath = @"kOverrideShouldRunFixedCutPath";
CORERECOGNITION_EXPORT NSString * const kCROverrideShouldRunFreeformInvertedPath = @"kCROverrideShouldRunFreeformInvertedPath";
CORERECOGNITION_EXPORT NSString * const kCROverrideShouldRunFreeformPath = @"kOverrideShouldRunFreeformPath";
CORERECOGNITION_EXPORT NSString * const kCROverrideShouldRunLandscapeFlatPrintedPath = @"kCROverrideShouldRunLandscapeFlatPrintedPath";
CORERECOGNITION_EXPORT NSString * const kCROverrideShouldRunOffline = @"kCROverrideShouldRunOffline";
CORERECOGNITION_EXPORT NSString * const kCROverrideShouldRunPortraitFlatPrintedPath = @"kCROverrideShouldRunPortraitFlatPrintedPath";

/* GUESS: type and value of the version symbols; placeholders matching this stub's version 1.0.0. */
CORERECOGNITION_EXPORT const double CoreRecognitionVersionNumber = 1.0;
CORERECOGNITION_EXPORT const unsigned char CoreRecognitionVersionString[] = "1.0.0";

static inline void CoreRecognitionForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define CORERECOGNITION_FWD_CLASS(Cls) \
	CORERECOGNITION_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CoreRecognitionForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CoreRecognitionForwardInvocation(self, inv); } \
	@end

CORERECOGNITION_FWD_CLASS(CRCameraReaderOutput)
CORERECOGNITION_FWD_CLASS(CRInsights)
CORERECOGNITION_FWD_CLASS(CRInsightsCodeSection)
CORERECOGNITION_FWD_CLASS(CRInsightsContext)
@implementation CRMLModel
@end

CORERECOGNITION_FWD_CLASS(CRMLCCModel)
CORERECOGNITION_FWD_CLASS(CRPollingTimer)
CORERECOGNITION_FWD_CLASS(CRCameraReader)
CORERECOGNITION_FWD_CLASS(CRCameraReaderOutputCameraText)
CORERECOGNITION_FWD_CLASS(CRCameraReaderOutputExpirationDate)
CORERECOGNITION_FWD_CLASS(CRCameraReaderOutputIDCard)
CORERECOGNITION_FWD_CLASS(CRCodeRedeemerLayer)
CORERECOGNITION_FWD_CLASS(CRCodeRedeemerView)
CORERECOGNITION_FWD_CLASS(CRMLEmbossedCardholderModel)
CORERECOGNITION_FWD_CLASS(CRMLEmbossedExpirationModel)
CORERECOGNITION_FWD_CLASS(CRMLEmbossedNumberModel)
CORERECOGNITION_FWD_CLASS(CRMLFlatModel)
CORERECOGNITION_FWD_CLASS(CRCodeRedeemerController)

#undef CORERECOGNITION_FWD_CLASS
