/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <IDSKVStore/IDSKVStore.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "IDSKVStore.m must be compiled with MRC (-fno-objc-arc)"
#endif

static inline void IDSKVStoreForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define IDSKVSTORE_FWD_CLASS(Cls) \
	IDSKVSTORE_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { IDSKVStoreForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { IDSKVStoreForwardInvocation(self, inv); } \
	@end

IDSKVSTORE_FWD_CLASS(IDSKVDeleteContext)
IDSKVSTORE_FWD_CLASS(IDSKVStore)

#undef IDSKVSTORE_FWD_CLASS
