/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <EmailAddressing/EmailAddressing.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "EmailAddressing.m must be compiled with MRC (-fno-objc-arc)"
#endif

/* GUESS: presence-only in Rung 4 probe; return NULL without modifying errno. */
EMAILADDRESSING_EXPORT void *EAAddressComment(void)
{
	return NULL;
}

static inline void EmailAddressingForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define EA_FWD_CLASS(Cls) \
	EMAILADDRESSING_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { EmailAddressingForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { EmailAddressingForwardInvocation(self, inv); } \
	@end

EA_FWD_CLASS(EAEmailAddressGenerator)
EA_FWD_CLASS(EAEmailAddressLists)
EA_FWD_CLASS(EAEmailAddressParser)
EA_FWD_CLASS(EAEmailAddressSet)
EA_FWD_CLASS(_EAEmailAddress)
EA_FWD_CLASS(_EAEmailAddressSetEnumerator)

#undef EA_FWD_CLASS
