/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Methods that are not known yet are logged and answer with zero. */
#import <darling-stub-forwarding.h>
#include <errno.h>

/* Stub logging must not change the errno the caller sees. */
static void vkc_forward(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define VKC_FWD_METHODS \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv \
	{ \
		vkc_forward(self, inv); \
	} \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv \
	{ \
		vkc_forward(self, inv); \
	}

#define VKC_FWD_CLASS(Cls) \
	VISIONKITCORE_EXPORT @implementation Cls \
	VKC_FWD_METHODS \
	@end

