/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <HeroDataClient/HeroDataClient.h>
#import <darling-stub-forwarding.h>
#include <errno.h>
#include <stdio.h>

#if __has_feature(objc_arc)
#error "HeroDataClient.m must be compiled with MRC (-fno-objc-arc)"
#endif

/* GUESS: exact C/ObjC declared type unknown (NSString *const vs CFStringRef). */
HERODATACLIENT_EXPORT NSString *const kATXHeroAppDecodeErrorDomain = @"com.apple.proactive.hero";
HERODATACLIENT_EXPORT NSString *const kATXHeroAppUninstalledOrUnknownBundleId = @"";
HERODATACLIENT_EXPORT NSString *const kATXHeroDataXPCInterfaceMachServiceName = @"com.apple.proactive.hero.AppPrediction.predictions";

/* GUESS: exact C types, bit widths, and macOS numeric values unknown; zero-initialized placeholders. */
HERODATACLIENT_EXPORT const int kATXHeroAppDecodeErrorCode = 0;
HERODATACLIENT_EXPORT const int kATXHeroAppDefaultIsTouristApp = 0;
HERODATACLIENT_EXPORT const int kATXHeroAppDefaultLatitudeAndLongitude = 0;
HERODATACLIENT_EXPORT const int kATXHeroAppDefaultRadius = 0;
HERODATACLIENT_EXPORT const int kATXHeroAppDefaultRank = 0;
HERODATACLIENT_EXPORT const int kATXHeroAppScoreNotSet = 0;
HERODATACLIENT_EXPORT const int kATXHeroAppUninstalledOrUnknownAdamId = 0;

/* GUESS: version symbol values were not probed. */
HERODATACLIENT_EXPORT const double HeroDataClientVersionNumber = 1.0;
HERODATACLIENT_EXPORT const unsigned char HeroDataClientVersionString[] = "HeroDataClient-1.0.0";

static void *hdc_stub_log(const char *name)
{
	int saved_errno = errno;
	fprintf(stderr, "Stub called: %s (HeroDataClient)\n", name);
	fflush(stderr);
	errno = saved_errno;
	return NULL;
}

/* GUESS: signatures, parameter types, return types, and behavior unknown. */
HERODATACLIENT_EXPORT void *ATXHeroDataXPCInterface(void)
{
	return hdc_stub_log("ATXHeroDataXPCInterface");
}

HERODATACLIENT_EXPORT void *ATXPBHeroAppPredictionReadFrom(void)
{
	return hdc_stub_log("ATXPBHeroAppPredictionReadFrom");
}

static void hdc_forward_invocation(BOOL is_class, id receiver, NSInvocation *inv)
{
	NSLog(@"Stub called: %c[%@ %@]", is_class ? '+' : '-',
	      NSStringFromClass([receiver class]),
	      NSStringFromSelector([inv selector]));
	void *result = NULL;
	[inv setReturnValue:&result];
}

#define HDC_FWD_CLASS(Cls) \
	HERODATACLIENT_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	+ (void)forwardInvocation:(NSInvocation *)inv { hdc_forward_invocation(YES, self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	- (void)forwardInvocation:(NSInvocation *)inv { hdc_forward_invocation(NO, self, inv); } \
	@end

HDC_FWD_CLASS(ATXHeroData)
HDC_FWD_CLASS(ATXHeroDataClient)
HDC_FWD_CLASS(ATXPBHeroAppPrediction)
