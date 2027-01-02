/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CORERECOGNITION_H
#define CORERECOGNITION_H

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <QuartzCore/CALayer.h>

#ifndef CORERECOGNITION_EXPORT
#define CORERECOGNITION_EXPORT __attribute__((visibility("default")))
#endif

CORERECOGNITION_EXPORT extern NSString * const CRCameraReaderErrorDomain;
CORERECOGNITION_EXPORT extern NSString * const CRCameraReaderIDCardCapturePathAutomatic;
CORERECOGNITION_EXPORT extern NSString * const CRCameraReaderIDCardCapturePathFallback;
CORERECOGNITION_EXPORT extern NSString * const CRCodeRedeemerErrorDomain;
CORERECOGNITION_EXPORT extern NSString * const CRCodeRedeemerInfoCodeKey;
CORERECOGNITION_EXPORT extern NSString * const CRCodeRedeemerInfoErrorKey;
CORERECOGNITION_EXPORT extern NSString * const CRCodeRedeemerInfoStatsKey;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsCardImageCutBufferKey;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsCardImageCutEmbossedBufferKey;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsCardImageFixedCutLandscape;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsCardImageFreeformLandscape;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsCardImageFreeformLandscapeInverted;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsCardImageFreeformPortrait;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsCardPointsKey;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsCardholderNameKey;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsCodeKey;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsContextImageOrientation;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsContextImageOrientationLandscape;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsContextImageOrientationLandscapeInverted;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsContextImageOrientationPortrait;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsContextImageOrientationPortraitInverted;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsContextImagePath;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsContextImagePathFixedCut;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsContextImagePathFreeform;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsContextRecognitionTextFeature;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsContextRecognitionTextFeatureGroup;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsDateResultsKey;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsEmbossedRegionsExpirationDate;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsEmbossedRegionsName;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsEmbossedRegionsNumber;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsEmbossedResultsFixedCutLandscape;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsEmbossedResultsFreeformLandscape;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsEmbossedResultsFreeformLandscapeInverted;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsEndToEndTimeKey;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsExpirationKey;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsNameResultsKey;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsNumberResultsKey;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsPerFrameTimeKey;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsRecognitionResultForExpDateEmbossed;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsRecognitionResultForNameEmbossed;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsRecognitionResultForNumberEmbossed;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsRecognitionResultsForRegion;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsReferenceExpirationKey;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsTextDetectorRegionsFixedCutLandscape;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsTextDetectorRegionsFreeformLandscape;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsTextDetectorRegionsFreeformLandscapeInverted;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsTextDetectorRegionsFreeformPortrait;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsTextDetectorResultsFixedCutLandscape;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsTextDetectorResultsFreeformLandscape;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsTextDetectorResultsFreeformLandscapeInverted;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsTextDetectorResultsFreeformPortrait;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsTextFeatureRecognitionTime;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsTotalRecognitionTimeCountKey;
CORERECOGNITION_EXPORT extern NSString * const CRInsightsTotalRecognitionTimeKey;
CORERECOGNITION_EXPORT extern NSString * const CROutputTypeCameraText;
CORERECOGNITION_EXPORT extern NSString * const CROutputTypeCreditCardCardholderName;
CORERECOGNITION_EXPORT extern NSString * const CROutputTypeCreditCardExpirationDate;
CORERECOGNITION_EXPORT extern NSString * const CROutputTypeCreditCardNumber;
CORERECOGNITION_EXPORT extern NSString * const CROutputTypeHomeKitCode;
CORERECOGNITION_EXPORT extern NSString * const CROutputTypeIDCardBack;
CORERECOGNITION_EXPORT extern NSString * const CROutputTypeIDCardFront;
CORERECOGNITION_EXPORT extern NSString * const CROutputTypeQRCode;
CORERECOGNITION_EXPORT extern NSString * const kCRMLModelArrayResultKey;
CORERECOGNITION_EXPORT extern NSString * const kCROverrideCaptureSessionManager;
CORERECOGNITION_EXPORT extern NSString * const kCROverrideRegionsFixedCutLandscape;
CORERECOGNITION_EXPORT extern NSString * const kCROverrideRegionsFreeformLandscape;
CORERECOGNITION_EXPORT extern NSString * const kCROverrideRegionsFreeformLandscapeInverted;
CORERECOGNITION_EXPORT extern NSString * const kCROverrideRegionsFreeformPortrait;
CORERECOGNITION_EXPORT extern NSString * const kCROverrideShouldRunEmbossedPath;
CORERECOGNITION_EXPORT extern NSString * const kCROverrideShouldRunFixedCutPath;
CORERECOGNITION_EXPORT extern NSString * const kCROverrideShouldRunFreeformInvertedPath;
CORERECOGNITION_EXPORT extern NSString * const kCROverrideShouldRunFreeformPath;
CORERECOGNITION_EXPORT extern NSString * const kCROverrideShouldRunLandscapeFlatPrintedPath;
CORERECOGNITION_EXPORT extern NSString * const kCROverrideShouldRunOffline;
CORERECOGNITION_EXPORT extern NSString * const kCROverrideShouldRunPortraitFlatPrintedPath;

/* GUESS: signatures unknown. */
CORERECOGNITION_EXPORT void *_createCGImageFromFile(void);
CORERECOGNITION_EXPORT void *_findCodeRectInImage(void);
CORERECOGNITION_EXPORT void *_findCodeRectInImageWithModel(void);
CORERECOGNITION_EXPORT void *_perspectiveCorrectImageWithTargetRect(void);
CORERECOGNITION_EXPORT void *_recognizeCodeImages(void);
CORERECOGNITION_EXPORT void *_segmentCodeImages(void);
CORERECOGNITION_EXPORT void *_segmentHomeKitCodeImages(void);
CORERECOGNITION_EXPORT void *allocatePixel8Buffer(void);
CORERECOGNITION_EXPORT void *bestMatchInStringCandidates(void);
CORERECOGNITION_EXPORT void *calculateImageBlur(void);
CORERECOGNITION_EXPORT void *calculatePointsWithPaddingInCorrectedSpace(void);
CORERECOGNITION_EXPORT void *ccArea1Rect(void);
CORERECOGNITION_EXPORT void *ccArea1RectScaleIndependent(void);
CORERECOGNITION_EXPORT void *ccArea2Rect(void);
CORERECOGNITION_EXPORT void *ccArea2RectScaleIndependent(void);
CORERECOGNITION_EXPORT void *ccCardRect(void);
CORERECOGNITION_EXPORT void *ccMMRectToUnitRect(void);
CORERECOGNITION_EXPORT void *ccMMRectToUnitRectIsPortait(void);
CORERECOGNITION_EXPORT void *ccUnitRectToMMRect(void);
CORERECOGNITION_EXPORT void *ccUnitRectToMMRectIsPortrait(void);
CORERECOGNITION_EXPORT void *checkCardCode(void);
CORERECOGNITION_EXPORT void *checkCodePrefix(void);
CORERECOGNITION_EXPORT void *checkPartialCodePrefix(void);
CORERECOGNITION_EXPORT void *closestNameInContacts(void);
CORERECOGNITION_EXPORT void *codeImage2char(void);
CORERECOGNITION_EXPORT void *codeImage2char10(void);
CORERECOGNITION_EXPORT void *codeImage2char12(void);
CORERECOGNITION_EXPORT void *computeReferenceDateFromString(void);
CORERECOGNITION_EXPORT void *cr_dispatch_async(void);
CORERECOGNITION_EXPORT void *createCGImageFromFile(void);
CORERECOGNITION_EXPORT void *createCachedContact(void);
CORERECOGNITION_EXPORT void *createFlippedImage(void);
CORERECOGNITION_EXPORT void *createImageFromBitmap(void);
CORERECOGNITION_EXPORT void *createImageScaledToSize(void);
CORERECOGNITION_EXPORT void *createPlanar420PixelBufferFromImageFile(void);
CORERECOGNITION_EXPORT void *cropImageRectangleFromImage(void);
CORERECOGNITION_EXPORT void *deviceModel(void);
CORERECOGNITION_EXPORT void *enrichedNumbersListHK(void);
CORERECOGNITION_EXPORT void *extractBestDateString(void);
CORERECOGNITION_EXPORT void *extractCardCode(void);
CORERECOGNITION_EXPORT void *extractCardCodeHK(void);
CORERECOGNITION_EXPORT void *extractCardNumberResults(void);
CORERECOGNITION_EXPORT void *extractCardholderNameResults(void);
CORERECOGNITION_EXPORT void *extractDigitCodeImages(void);
CORERECOGNITION_EXPORT void *extractExpirationDateResults(void);
CORERECOGNITION_EXPORT void *extractRotationCorrectedImage(void);
CORERECOGNITION_EXPORT void *extractValidDateStrings(void);
CORERECOGNITION_EXPORT void *isLeastBlurryFrame(void);
CORERECOGNITION_EXPORT void *isNonNameString(void);
CORERECOGNITION_EXPORT void *isValidCodeLocation(void);
CORERECOGNITION_EXPORT void *isValidNameLocationForCode(void);
CORERECOGNITION_EXPORT void *isValidNameString(void);
CORERECOGNITION_EXPORT void *keepAllLayersWithinHorizontalBounds(void);
CORERECOGNITION_EXPORT void *matchAgainstContact(void);
CORERECOGNITION_EXPORT void *recognizeCodeImages(void);
CORERECOGNITION_EXPORT void *rectFromPoints(void);
CORERECOGNITION_EXPORT void *rotateBuffer180(void);
CORERECOGNITION_EXPORT void *rotationFromPoints(void);
CORERECOGNITION_EXPORT void *secondsBetweenTimestamps(void);
CORERECOGNITION_EXPORT void *shouldLogImages(void);
CORERECOGNITION_EXPORT void *sortOverlappingCALayers(void);
CORERECOGNITION_EXPORT void *stringByTransliteratingNameToPinyin(void);
CORERECOGNITION_EXPORT void *stringCandidatesByTransliteratingNameToRomaji(void);

/* GUESS: type and value of the version symbols; placeholders matching this stub's version 1.0.0. */
CORERECOGNITION_EXPORT extern const double CoreRecognitionVersionNumber;
CORERECOGNITION_EXPORT extern const unsigned char CoreRecognitionVersionString[];

CORERECOGNITION_EXPORT @interface CRCameraReaderOutput : NSObject @end
CORERECOGNITION_EXPORT @interface CRInsights : NSObject @end
CORERECOGNITION_EXPORT @interface CRInsightsCodeSection : NSObject @end
CORERECOGNITION_EXPORT @interface CRInsightsContext : NSObject @end
CORERECOGNITION_EXPORT @interface CRPollingTimer : NSObject @end
CORERECOGNITION_EXPORT @interface CRCameraReader : NSViewController @end
CORERECOGNITION_EXPORT @interface CRCameraReaderOutputCameraText : CRCameraReaderOutput @end
CORERECOGNITION_EXPORT @interface CRCameraReaderOutputExpirationDate : CRCameraReaderOutput @end
CORERECOGNITION_EXPORT @interface CRCameraReaderOutputIDCard : CRCameraReaderOutput @end
CORERECOGNITION_EXPORT @interface CRCodeRedeemerLayer : CALayer @end
CORERECOGNITION_EXPORT @interface CRCodeRedeemerView : NSView @end
/* Not exported by macOS; the guest probe saw it as the superclass of CRMLCCModel. */
@interface CRMLModel : NSObject @end
CORERECOGNITION_EXPORT @interface CRMLCCModel : CRMLModel @end
CORERECOGNITION_EXPORT @interface CRMLEmbossedCardholderModel : CRMLCCModel @end
CORERECOGNITION_EXPORT @interface CRMLEmbossedExpirationModel : CRMLCCModel @end
CORERECOGNITION_EXPORT @interface CRMLEmbossedNumberModel : CRMLCCModel @end
CORERECOGNITION_EXPORT @interface CRMLFlatModel : CRMLCCModel @end
CORERECOGNITION_EXPORT @interface CRCodeRedeemerController : CRCameraReader @end

#endif
