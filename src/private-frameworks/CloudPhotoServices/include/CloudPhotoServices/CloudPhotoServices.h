/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CLOUDPHOTOSERVICES_H
#define CLOUDPHOTOSERVICES_H

#import <Foundation/Foundation.h>
#include <stdint.h>

#ifndef CLOUDPHOTOSERVICES_EXPORT
#define CLOUDPHOTOSERVICES_EXPORT __attribute__((visibility("default")))
#endif

extern CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionAudioTrackGroupHandlingKey;
extern CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionBakeInOrientationKey;
extern CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionColorOutputKey;
extern CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionExportPresetKey;
extern CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionIsPassthroughConversionKey;
extern CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionLivePhotoPairingIdentifierKey;
extern CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionMaximumPixelCountKey;
extern CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionOriginatingSignatureKey;
extern CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionOutputFileTypeKey;
extern CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionRenderOriginatingSignatureKey;
extern CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionRequestReasonKey;
extern CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionTargetFileSizeKey;
extern CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesVideoConversionPowerEfficiencyKey;
extern CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesVideoConversionPowerEfficiencyMinimumDurationKey;
extern CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesVideoConversionPowerEfficiencyOverrideUserDefaultsKey;

/* GUESS: presence-only in Rung 4 probe; true types, values, and kinds unknown. */
extern CLOUDPHOTOSERVICES_EXPORT int64_t CloudPhotoServicesRetryCount;
extern CLOUDPHOTOSERVICES_EXPORT int64_t CloudPhotoServicesRetryDelay;
CLOUDPHOTOSERVICES_EXPORT void *_logDropDerivatives(void);

CLOUDPHOTOSERVICES_EXPORT
@interface CloudPhotoServices : NSObject
@end

CLOUDPHOTOSERVICES_EXPORT
@interface CloudPhotoServicesUtilities : NSObject
@end

#endif
