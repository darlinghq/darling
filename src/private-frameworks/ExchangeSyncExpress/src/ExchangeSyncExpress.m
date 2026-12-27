/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <ExchangeSyncExpress/ExchangeSyncExpress.h>
#import <darling-stub-forwarding.h>
#include <errno.h>
#include <stdio.h>

#if __has_feature(objc_arc)
#error "ExchangeSyncExpress.m must be compiled with MRC (-fno-objc-arc)"
#endif

#define ESE_EXPORT __attribute__((visibility("default")))

ESE_EXPORT NSString *const ESDCalendarDirectorySearchRecordType_Groups = @"Groups";
ESE_EXPORT NSString *const ESDCalendarDirectorySearchRecordType_Locations = @"Locations";
ESE_EXPORT NSString *const ESDCalendarDirectorySearchRecordType_Resources = @"Resources";
ESE_EXPORT NSString *const ESDCalendarDirectorySearchRecordType_Users = @"Users";
ESE_EXPORT NSString *const ESErrorDomain = @"DAErrorDomain";
ESE_EXPORT NSString *const kESDPortName = @"com.apple.exchange.exchangesyncd";
ESE_EXPORT NSString *const kESExchangeAccountWipeOnly = @"ESExchangeAccountWipeOnly";
ESE_EXPORT NSString *const kESExchangeDeviceID = @"ESExchangeDeviceID";
ESE_EXPORT NSString *const kESExchangeUserEnrollmentMode = @"ESExchangeUserEnrollmentMode";
ESE_EXPORT NSString *const kESMailChangeNotification = @"com.apple.exchangesyncd.ping";

/* GUESS: probe reported NON_OBJC_OR_FAULT; exact C type/value unknown. */
ESE_EXPORT const char *const ExchangeSyncDaemonShutdownRequestNoteName = "ExchangeSyncDaemonShutdownRequestNoteName";

/* GUESS: exact version values unknown. */
ESE_EXPORT double ExchangeSyncExpressVersionNumber = 1.0;
ESE_EXPORT const unsigned char ExchangeSyncExpressVersionString[] = "@(#)PROGRAM:ExchangeSyncExpress\n";

/* GUESS: arity, parameter types, and return type unknown; safe NULL return. */
ESE_EXPORT void *ESECalendarAvailabilityTypeAsString(void)
{
	int saved = errno;
	fprintf(stderr, "STUB: ExchangeSyncExpress: ESECalendarAvailabilityTypeAsString\n");
	errno = saved;
	return NULL;
}

#define ESE_FWD_CLASS(Cls) \
	ESE_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	+ (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	- (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	@end

ESE_FWD_CLASS(ESDAMContainerIDCacheKey)
ESE_FWD_CLASS(ESDConnection)
ESE_FWD_CLASS(ESDownloadContext)
ESE_FWD_CLASS(ESECalendarAvailabilityContext)
ESE_FWD_CLASS(ESECalendarAvailabilitySpan)
ESE_FWD_CLASS(ESECalendarDirectorySearchContext)
ESE_FWD_CLASS(ESECalendarDirectorySearchResult)
ESE_FWD_CLASS(ESEGrantedDelegate)
ESE_FWD_CLASS(ESEGrantedDelegateContext)
ESE_FWD_CLASS(ESEGrantedDelegatesListContext)
ESE_FWD_CLASS(ESSharedCalendarContext)
