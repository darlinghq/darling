/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <RegulatoryDomain/RegulatoryDomain.h>
#import <darling-stub-forwarding.h>
#include <errno.h>
#include <stdio.h>

#if __has_feature(objc_arc)
#error "RegulatoryDomain.m must be compiled with MRC (-fno-objc-arc)"
#endif

/* GUESS: exact C/ObjC declared type unknown (NSString *const vs CFStringRef). */
REGULATORYDOMAIN_EXPORT NSString *const kRDUpdateKeyCountryCodes = @"kRDUpdateKeyCountryCodes";
REGULATORYDOMAIN_EXPORT NSString *const kRDUpdateKeyInDisputedArea = @"kRDUpdateKeyInDisputedArea";
REGULATORYDOMAIN_EXPORT NSString *const kRegulatoryDomainMontaraUpdateNotification = @"com.apple.RegulatoryDomain.MontaraUpdateNotification";
REGULATORYDOMAIN_EXPORT NSString *const kRegulatoryDomainUpdateNotification = @"kRegulatoryDomainUpdateNotification";

/* GUESS: exact C types, widths, and values unknown; zero-initialized int placeholders. */
REGULATORYDOMAIN_EXPORT const int kRDPriorityGEOIP = 0;
REGULATORYDOMAIN_EXPORT const int kRDPriorityNearbyCellsMCC = 0;
REGULATORYDOMAIN_EXPORT const int kRDPriorityServingCellMCC = 0;
REGULATORYDOMAIN_EXPORT const int kRDPrioritySingleLocation = 0;
REGULATORYDOMAIN_EXPORT const int kRDPriorityWiFiAP = 0;

static void *rd_stub_log(const char *name)
{
	int saved_errno = errno;
	fprintf(stderr, "Stub called: %s (RegulatoryDomain)\n", name);
	fflush(stderr);
	errno = saved_errno;
	return NULL;
}

#define RD_STUB_FN(Name) \
	REGULATORYDOMAIN_EXPORT void *Name(void) \
	{ \
		return rd_stub_log(#Name); \
	}

/* GUESS: signatures, parameter types, return types, and behavior unknown. */
RD_STUB_FN(RDClearCacheData)
RD_STUB_FN(RDForceCacheRecompute)
RD_STUB_FN(RDKickstartDaemon)
RD_STUB_FN(RDSetCacheLockState)
RD_STUB_FN(RDTriggerUpdateToEligibilityEngine)
RD_STUB_FN(RDUpdateCountryCodeFromMCC)
RD_STUB_FN(RDUpdateCountryCodeFromPeer)
RD_STUB_FN(RDUpdateCountryCodeFromPeerInfo)
RD_STUB_FN(RDUpdateCountryCodeFromWiFiAPs)
RD_STUB_FN(RDUpdateCountryCodeInfoFromLocation)
RD_STUB_FN(RDUpdateCountryCodesFromGeoIP)
RD_STUB_FN(RDUpdateCountryCodesFromLocation)
RD_STUB_FN(RDUpdateCountryCodesFromNearbyCells)
RD_STUB_FN(RDUpdateCountryCodesFromPeer)
RD_STUB_FN(RDUpdateCountryCodesFromServingCell)
RD_STUB_FN(RDUpdateCountryCodesFromWiFiAPs)

/* Format + vs - explicitly so diagnostics distinguish class and instance calls. */
static void rd_forward_invocation(BOOL is_class, id receiver, NSInvocation *inv)
{
	NSLog(@"Stub called: %c[%@ %@]", is_class ? '+' : '-',
	      NSStringFromClass([receiver class]),
	      NSStringFromSelector([inv selector]));
	void *result = NULL;
	[inv setReturnValue:&result];
}

#define RD_FWD_CLASS(Cls) \
	REGULATORYDOMAIN_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	+ (void)forwardInvocation:(NSInvocation *)inv { rd_forward_invocation(YES, self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	- (void)forwardInvocation:(NSInvocation *)inv { rd_forward_invocation(NO, self, inv); } \
	@end

RD_FWD_CLASS(RDCachedData)
RD_FWD_CLASS(RDEstimate)
RD_FWD_CLASS(RDStatusShareWrapper)
