/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <MailService/MailService.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "MailService.m must be compiled with MRC (-fno-objc-arc)"
#endif

MAILSERVICE_EXPORT NSString * const MSPersistenceInfoKeyLastUsedVersionDirectoryName = @"LastUsedVersionDirectoryName";
MAILSERVICE_EXPORT NSString * const MSPersistenceInfoKeyVersionDirectoryIdentifiers = @"VersionDirectoryIdentifiers";

static inline void MailServiceForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define MAILSERVICE_FWD_CLASS(Cls) \
	MAILSERVICE_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { MailServiceForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { MailServiceForwardInvocation(self, inv); } \
	@end

MAILSERVICE_FWD_CLASS(MSClient)
MAILSERVICE_FWD_CLASS(MSEmailModel)
MAILSERVICE_FWD_CLASS(MSExternalUpdatesManager)

#undef MAILSERVICE_FWD_CLASS
