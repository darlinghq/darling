/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <PDS/PDS.h>
#import <darling-stub-forwarding.h>
#include <errno.h>
#include <stdio.h>

#if __has_feature(objc_arc)
#error "PDS.m must be compiled with MRC (-fno-objc-arc)"
#endif

PDS_EXPORT NSString * const PDSCDCacheErrorDomain = @"com.apple.pds.error.cd";
PDS_EXPORT NSString * const PDSInternalClientIDEntitlementKey = @"com.apple.pds.clientid";
PDS_EXPORT NSString * const PDSInternalDaemonMachServiceName = @"com.apple.identityservicesd.pds";
PDS_EXPORT NSString * const PDSInternalToolEntitlementKey = @"com.apple.pds.testtool";
PDS_EXPORT NSString * const PDSInternalWildcardClientID = @"com.apple.pds.wildcardtopic";
PDS_EXPORT NSString * const PDSRegistrarErrorDomain = @"com.apple.pds.error.registrar";
PDS_EXPORT NSString * const PDSUserErrorDomain = @"com.apple.pds.error.user";
PDS_EXPORT NSString * const PDSXPCErrorDomain = @"com.apple.pds.error.xpc";

/* Value observed via Darling guest C-string probe (Rung 4). */
PDS_EXPORT const char * const PDSHeartbeatMaintenanceXPCActivityIdentifier = "com.apple.ids.pds.maintenanceCheck";

static void *pds_stub_log(const char *sym)
{
	int saved_errno = errno;
	fprintf(stderr, "Stub called: %s (PDS)\n", sym);
	fflush(stderr);
	errno = saved_errno;
	return NULL;
}

/* GUESS: exact parameter lists and return types unknown. */
#define PDS_STUB_FN(Name) \
	PDS_EXPORT void *Name(void) \
	{ \
		return pds_stub_log(#Name); \
	}

PDS_STUB_FN(PDSStringForEntryState)
PDS_STUB_FN(pds_defaultLog)
PDS_STUB_FN(pds_oversizedLog)
PDS_STUB_FN(pds_serverBagLog)

static void pds_forward_invocation(id receiver, NSInvocation *inv)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, inv);
	errno = saved_errno;
}

#define PDS_FWD_CLASS(Cls) \
	PDS_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig != nil ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv \
	{ \
		pds_forward_invocation(self, inv); \
	} \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig != nil ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv \
	{ \
		pds_forward_invocation(self, inv); \
	} \
	@end

PDS_FWD_CLASS(PDSEntry)
PDS_FWD_CLASS(PDSRegistrar)
PDS_FWD_CLASS(PDSRegistration)
PDS_FWD_CLASS(PDSRemoteRegistry)
PDS_FWD_CLASS(PDSUser)
PDS_FWD_CLASS(PDSXPCAdapter)
PDS_FWD_CLASS(PDSXPCConnector)
PDS_FWD_CLASS(PDSXPCInterface)
