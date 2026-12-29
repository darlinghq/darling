/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <IMAP/IMAP.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "IMAP.m must be compiled with MRC (-fno-objc-arc)"
#endif

IMAP_EXPORT NSString * const IMAPIdName = @"name";

static inline void IMAPForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define IMAP_FWD_CLASS(Cls) \
	IMAP_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { IMAPForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { IMAPForwardInvocation(self, inv); } \
	@end

IMAP_FWD_CLASS(IMAPFramework)
IMAP_FWD_CLASS(IMAPConnection)

#undef IMAP_FWD_CLASS

static char kIMAPUserAgentKey;

@implementation IMAPFramework (UserAgent)
+ (void)setUserAgent:(NSString *)userAgent
{
	NSString *valid = [userAgent isKindOfClass:[NSString class]] ? userAgent : nil;
	objc_setAssociatedObject([IMAPFramework class], &kIMAPUserAgentKey, valid, OBJC_ASSOCIATION_COPY);
}

+ (NSString *)userAgent
{
	return objc_getAssociatedObject([IMAPFramework class], &kIMAPUserAgentKey);
}
@end
