/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CloudPhotoServices/CloudPhotoServices.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CloudPhotoServices.m must be compiled with MRC (-fno-objc-arc)"
#endif

CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionAudioTrackGroupHandlingKey = @"CloudPhotoServicesOptionAudioTrackGroupHandlingKey";
CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionBakeInOrientationKey = @"CloudPhotoServicesOptionBakeInOrientationKey";
CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionColorOutputKey = @"CloudPhotoServicesOptionColorOutputKey";
CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionExportPresetKey = @"CloudPhotoServicesOptionExportPresetKey";
CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionIsPassthroughConversionKey = @"CloudPhotoServicesOptionIsPassthroughConversionKey";
CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionLivePhotoPairingIdentifierKey = @"CloudPhotoServicesOptionLivePhotoPairingIdentifierKey";
CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionMaximumPixelCountKey = @"CloudPhotoServicesOptionMaximumPixelCountKey";
CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionOriginatingSignatureKey = @"CloudPhotoServicesOptionOriginatingSignatureKey";
CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionOutputFileTypeKey = @"CloudPhotoServicesOptionOutputFileTypeKey";
CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionRenderOriginatingSignatureKey = @"CloudPhotoServicesOptionRenderOriginatingSignatureKey";
/* Observed Rung 4 value omits "Option". */
CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionRequestReasonKey = @"CloudPhotoServicesRequestReasonKey";
CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesOptionTargetFileSizeKey = @"CloudPhotoServicesOptionTargetFileSizeKey";
CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesVideoConversionPowerEfficiencyKey = @"CloudPhotoServicesVideoConversionPowerEfficiencyKey";
CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesVideoConversionPowerEfficiencyMinimumDurationKey = @"CloudPhotoServicesVideoConversionPowerEfficiencyMinimumDurationKey";
/* Observed Rung 4 value omits "UserDefaultsKey". */
CLOUDPHOTOSERVICES_EXPORT NSString * const CloudPhotoServicesVideoConversionPowerEfficiencyOverrideUserDefaultsKey = @"CloudPhotoServicesVideoConversionPowerEfficiencyOverride";

/* GUESS: presence-only in Rung 4 probe; zero-initialized placeholders / NULL-returning stub. */
CLOUDPHOTOSERVICES_EXPORT int64_t CloudPhotoServicesRetryCount = 0;
CLOUDPHOTOSERVICES_EXPORT int64_t CloudPhotoServicesRetryDelay = 0;

CLOUDPHOTOSERVICES_EXPORT void *_logDropDerivatives(void)
{
	return NULL;
}

static inline void CloudPhotoServicesForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define CPS_FWD_CLASS(Cls) \
	CLOUDPHOTOSERVICES_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CloudPhotoServicesForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CloudPhotoServicesForwardInvocation(self, inv); } \
	@end

CPS_FWD_CLASS(CloudPhotoServices)
CPS_FWD_CLASS(CloudPhotoServicesUtilities)

#undef CPS_FWD_CLASS
