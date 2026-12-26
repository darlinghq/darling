/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <FTClientServices/FTClientServices.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "FTClientServices.m must be compiled with MRC (-fno-objc-arc)"
#endif

FTCLIENTSERVICES_EXPORT NSString * const FTCServiceAvailabilityAvailabilityKey = @"availability";
FTCLIENTSERVICES_EXPORT NSString * const FTCServiceAvailabilityDidChangeNotification = @"__FTCServiceAvailabilityDidChangeNotification";
FTCLIENTSERVICES_EXPORT NSString * const FTCServiceAvailabilityServiceTypeKey = @"servicetype";
FTCLIENTSERVICES_EXPORT NSString * const FTCServiceNameCalling = @"Calling";
FTCLIENTSERVICES_EXPORT NSString * const FTCServiceNameFaceTime = @"FaceTime";
FTCLIENTSERVICES_EXPORT NSString * const FTCServiceNameMadrid = @"iMessage";
FTCLIENTSERVICES_EXPORT NSString * const FTCServiceNameiMessage = @"iMessage";

/* GUESS: presence-only in Rung 4 probe; return NULL without modifying errno. */
FTCLIENTSERVICES_EXPORT void *FTCServiceNameForServiceType(void)
{
	return NULL;
}

FTCLIENTSERVICES_EXPORT void *FTCServiceTypeForServiceName(void)
{
	return NULL;
}

static inline void FTClientServicesForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

FTCLIENTSERVICES_EXPORT
@implementation FTCServiceAvailabilityCenter

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s
{
	NSMethodSignature *sig = [super methodSignatureForSelector:s];
	return sig ? sig : DarlingStubMethodSignature(s);
}

+ (void)forwardInvocation:(NSInvocation *)inv
{
	FTClientServicesForwardInvocation(self, inv);
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)s
{
	NSMethodSignature *sig = [super methodSignatureForSelector:s];
	return sig ? sig : DarlingStubMethodSignature(s);
}

- (void)forwardInvocation:(NSInvocation *)inv
{
	FTClientServicesForwardInvocation(self, inv);
}

@end
