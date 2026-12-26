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
