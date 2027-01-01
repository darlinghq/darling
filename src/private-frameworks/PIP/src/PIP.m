/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <PIP/PIP.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "PIP.m must be compiled with MRC (-fno-objc-arc)"
#endif

PIP_EXPORT NSString * const PIPMachServiceName = @"com.apple.PIPAgent";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define PIP_STUB_FN(fn) PIP_EXPORT void *fn(void) { return NULL; }
PIP_STUB_FN(PIPContentTypeCopyDescription)
PIP_STUB_FN(PIPControlStyleCopyDescription)
PIP_STUB_FN(PIPPrerollContentTypeCopyDescription)
PIP_STUB_FN(_PIPLogError)
#undef PIP_STUB_FN

static inline void PIPForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define PIP_FWD_CLASS(Cls) \
	PIP_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { PIPForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { PIPForwardInvocation(self, inv); } \
	@end

PIP_FWD_CLASS(PIPAgentProxy)
PIP_FWD_CLASS(PIPPlaybackState)
PIP_FWD_CLASS(PIPPrerollAttributes)
PIP_FWD_CLASS(PIPMutablePlaybackState)
PIP_FWD_CLASS(PIPViewController)

#undef PIP_FWD_CLASS
