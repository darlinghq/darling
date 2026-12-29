/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <STSXPCHelperClient/STSXPCHelperClient.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "STSXPCHelperClient.m must be compiled with MRC (-fno-objc-arc)"
#endif

/* GUESS: CONST bindings observed without distinguishing NSString * const from CFStringRef. */
STSXPCHELPERCLIENT_EXPORT NSString * const NFCD_XPCHELPER_ERROR_DOMAIN = @"nfcd";
STSXPCHELPERCLIENT_EXPORT NSString * const STSUAStepupEventKeyAppletIdentifier = @"appletIdentifier";
STSXPCHELPERCLIENT_EXPORT NSString * const STSUAStepupEventKeyEndpointData = @"endpointIdentifier";
STSXPCHELPERCLIENT_EXPORT NSString * const STSUAStepupEventKeyProtocolVersion = @"ProtocolVersion";
STSXPCHELPERCLIENT_EXPORT NSString * const STSUAStepupEventKeySharedSecretData = @"sharedSecret";
STSXPCHELPERCLIENT_EXPORT NSString * const STS_XCPHELPER_ERROR_BT_SUBDOMAIN = @"BluetoothDomain";
STSXPCHELPERCLIENT_EXPORT NSString * const STS_XCPHELPER_ERROR_DOMAIN = @"STSXPCHelperErrorDomain";
STSXPCHELPERCLIENT_EXPORT NSString * const STS_XCPHELPER_ERROR_WIFI_SUBDOMAIN = @"WifiDomain";

/* GUESS: real symbol kind (function vs data), signature, and contents unknown;
 * minimal C stubs returning NULL with zero logging or side effects. */
STSXPCHELPERCLIENT_EXPORT void *STSBluetoothErrorDescriptions(void) { return NULL; }
STSXPCHELPERCLIENT_EXPORT void *STSWifiErrorDescriptions(void) { return NULL; }
STSXPCHELPERCLIENT_EXPORT void *STSXPCHelperErrorDescriptions(void) { return NULL; }

static void stsxpc_forward_invocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define STSXPC_FWD_ROOT_CLASS(Cls) \
	STSXPCHELPERCLIENT_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { stsxpc_forward_invocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { stsxpc_forward_invocation(self, inv); } \
	@end

#define STSXPC_FWD_SUBCLASS(Cls) \
	STSXPCHELPERCLIENT_EXPORT @implementation Cls \
	@end

STSXPC_FWD_ROOT_CLASS(STSCHAlternativeCarrier)
STSXPC_FWD_SUBCLASS(STSCHBluetoothAlternativeCarrier)
STSXPC_FWD_ROOT_CLASS(STSCHNdefRecordBundle)
STSXPC_FWD_SUBCLASS(STSCHNfcAlternativeCarrier)
STSXPC_FWD_SUBCLASS(STSCHWiFiAwareAlternativeCarrier)
STSXPC_FWD_ROOT_CLASS(STSCHWiFiAwareDiscoveryChannelInfo)
STSXPC_FWD_ROOT_CLASS(STSCHWiFiAwareSecurityInfo)
STSXPC_FWD_ROOT_CLASS(STSConnectionHandover)
STSXPC_FWD_ROOT_CLASS(STSDiffieHellmanParameter)
STSXPC_FWD_ROOT_CLASS(STSHelperLibrary)
STSXPC_FWD_ROOT_CLASS(STSNDEFRecord)
STSXPC_FWD_ROOT_CLASS(STSRemoteTransceiverProxy)

#undef STSXPC_FWD_ROOT_CLASS
#undef STSXPC_FWD_SUBCLASS
