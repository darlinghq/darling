/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Reveal/Reveal.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "Reveal.m must be compiled with MRC (-fno-objc-arc)"
#endif

/* GUESS: exact types and values not dereferenced in Rung 4 probe. */
REVEAL_EXPORT double RevealVersionNumber = 1.0;
REVEAL_EXPORT const unsigned char RevealVersionString[] = "@(#)PROGRAM:Reveal  PROJECT:Reveal-1\n";

static inline void RevealForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define REVEAL_FWD_CLASS(Cls) \
	REVEAL_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { RevealForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { RevealForwardInvocation(self, inv); } \
	@end

REVEAL_FWD_CLASS(RVPresenter)
REVEAL_FWD_CLASS(RVPresentingContext)

#undef REVEAL_FWD_CLASS
