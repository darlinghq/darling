/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <IncomingCallFilter/IncomingCallFilter.h>
#import <darling-stub-forwarding.h>
#include <errno.h>
#include <stddef.h>

#if __has_feature(objc_arc)
#error "IncomingCallFilter.m must be compiled with MRC (-fno-objc-arc)"
#endif

/* 5 string constants; exact values from Rung 4 Darling guest probe. NSString * const pointer type is GUESS. */
INCOMINGCALLFILTER_EXPORT NSString * const ICFServiceIdentifierFaceTime = @"kICFServiceIdentifierFaceTime";
INCOMINGCALLFILTER_EXPORT NSString * const ICFServiceIdentifierFaceTimeAudio = @"kICFServiceIdentifierFaceTimeAudio";
INCOMINGCALLFILTER_EXPORT NSString * const ICFServiceIdentifierTelephony = @"kICFServiceIdentifierTelephony";
INCOMINGCALLFILTER_EXPORT NSString * const ICFServiceIdentifierTelephonyRelay = @"kICFServiceIdentifierTelephonyRelay";
INCOMINGCALLFILTER_EXPORT NSString * const ICFUnknownID = @"kICFUnknownID";

/* GUESS: signatures, data-vs-function kind, and 0/NULL return values are placeholder stubs pending a verified caller or higher-rung source. */
INCOMINGCALLFILTER_EXPORT void *ICFCallProviderShouldAllowIncomingCall(void)
{
	return NULL;
}

INCOMINGCALLFILTER_EXPORT void *ICFCallProviderShouldAllowIncomingCallWithQueue(void)
{
	return NULL;
}

INCOMINGCALLFILTER_EXPORT void *ICFRegisterCallFilterBlockWithIdentifier(void)
{
	return NULL;
}

INCOMINGCALLFILTER_EXPORT void *ICFRegisterCallFilterResultBlockWithIdentifier(void)
{
	return NULL;
}

INCOMINGCALLFILTER_EXPORT void *ICFUnregisterCallFilterBlockWithIdentifier(void)
{
	return NULL;
}

INCOMINGCALLFILTER_EXPORT void *ICFUnregisterCallFilterResultBlockWithIdentifier(void)
{
	return NULL;
}

INCOMINGCALLFILTER_EXPORT @implementation ICFCallServer

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s
{
	NSMethodSignature *sig = [super methodSignatureForSelector:s];
	return sig ? sig : DarlingStubMethodSignature(s);
}

+ (void)forwardInvocation:(NSInvocation *)inv
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(self, inv);
	errno = saved_errno;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)s
{
	NSMethodSignature *sig = [super methodSignatureForSelector:s];
	return sig ? sig : DarlingStubMethodSignature(s);
}

- (void)forwardInvocation:(NSInvocation *)inv
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(self, inv);
	errno = saved_errno;
}

@end
