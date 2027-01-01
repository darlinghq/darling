/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <MediaStream/MediaStream.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "MediaStream.m must be compiled with MRC (-fno-objc-arc)"
#endif

/* Resolved NSString constants (17 symbols). */
MEDIASTREAM_EXPORT NSString * const kMSASConnectionErrorDomain = @"MSASConnectionErrorDomain";
MEDIASTREAM_EXPORT NSString * const kMSASServiceName = @"com.apple.mediastream.sharing";
MEDIASTREAM_EXPORT NSString * const kMSAuthenticationManagerDidReceiveAuthenticationChangeNotification = @"MSAuthenticationManagerDidReceiveAuthenticationChangeNotification";
MEDIASTREAM_EXPORT NSString * const kMSBatteryPowerMonitorExternalPowerSourceChangedNotification = @"MSBatteryPowerMonitorExternalPowerSourceChangedNotification";
MEDIASTREAM_EXPORT NSString * const kMSCServerSideConfigurationDidChangeNotification = @"MSCServerSideConfigurationDidChangeNotification";
MEDIASTREAM_EXPORT NSString * const kMSCXPCReplyError = @"error";
MEDIASTREAM_EXPORT NSString * const kMSCXPCReplyRetval = @"retval";
MEDIASTREAM_EXPORT NSString * const kMSIDSFacility = @"IDS";
MEDIASTREAM_EXPORT NSString * const kMSMMCSFacility = @"mmcs";
MEDIASTREAM_EXPORT NSString * const kMSMachServiceName = @"com.apple.mediastream.mstreamd";
MEDIASTREAM_EXPORT NSString * const kMSPerfFacility = @"perf";
MEDIASTREAM_EXPORT NSString * const kMSPhotoStreamFacility = @"PS";
MEDIASTREAM_EXPORT NSString * const kMSPowerBudgetDidBeginAllowingFileTransferNotification = @"MSPowerBudgetDidBeginAllowingFileTransferNotification";
MEDIASTREAM_EXPORT NSString * const kMSPowerBudgetDidEndAllowingFileTransferNotification = @"MSPowerBudgetDidEndAllowingFileTransferNotification";
MEDIASTREAM_EXPORT NSString * const kMSSharedStreamFacility = @"AS";
MEDIASTREAM_EXPORT NSString * const kMSmstreamdErrorDomain = @"mstreamdErrorDomain";
MEDIASTREAM_EXPORT NSString * const kMSmstreamdFacility = @"mstreamd";

/* GUESS: unresolved constant candidates (types and values unknown); NULL slots with no side effects. */
MEDIASTREAM_EXPORT const void * const kMSServerSideConfigurationDidChangeNotification = NULL;
MEDIASTREAM_EXPORT const void * const kXPCSequenceKey = NULL;

/* GUESS: presence-only stubs (signatures and behaviors unknown); return NULL/0 with no side effects. */
MEDIASTREAM_EXPORT void *MSAlbumSharingInitialize(void) { return NULL; }
MEDIASTREAM_EXPORT void *MSMSLocalizedString(void) { return NULL; }
MEDIASTREAM_EXPORT void *MSMediaStreamInitialize(void) { return NULL; }
MEDIASTREAM_EXPORT void *XPCSetLogBlocks(void) { return NULL; }
MEDIASTREAM_EXPORT void *_MSASSetDaemon(void) { return NULL; }
MEDIASTREAM_EXPORT void *_MSSetDaemon(void) { return NULL; }
MEDIASTREAM_EXPORT void *_XPCLog(void) { return NULL; }
MEDIASTREAM_EXPORT void *_XPCShouldLog(void) { return NULL; }

/* Preserve caller errno across stub forwarding, including when stderr is closed. */
static void ms_forward(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define MS_FWD_CLASS(Cls) \
	MEDIASTREAM_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv \
	{ \
		ms_forward(self, inv); \
	} \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv \
	{ \
		ms_forward(self, inv); \
	} \
	@end

MS_FWD_CLASS(MSAMNotificationInfo)
MS_FWD_CLASS(MSASConnection)
MS_FWD_CLASS(MSASPlatformImplementation)
MS_FWD_CLASS(MSAlertManager)
MS_FWD_CLASS(MSAuthenticationManager)
MS_FWD_CLASS(MSBatteryPowerMonitor)
MS_FWD_CLASS(MSClientSidePauseContext)
MS_FWD_CLASS(MSConnection)
MS_FWD_CLASS(MSMSPlatform)
MS_FWD_CLASS(MSPBTimerContext)
MS_FWD_CLASS(MSPauseManager)
MS_FWD_CLASS(MSPowerAssertionManager)
MS_FWD_CLASS(MSPowerBudget)
MS_FWD_CLASS(XPCClientConnection)
MS_FWD_CLASS(XPCNSClientConnection)
MS_FWD_CLASS(XPCNSRequest)
MS_FWD_CLASS(XPCNSServiceConnection)
MS_FWD_CLASS(XPCNSServiceListener)
MS_FWD_CLASS(XPCRequest)
MS_FWD_CLASS(XPCServiceConnection)
MS_FWD_CLASS(XPCServiceListener)
