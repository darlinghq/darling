/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Recap/Recap.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "Recap.m must be compiled with MRC (-fno-objc-arc)"
#endif

RECAP_EXPORT NSString * const kRPCEventStreamErrorDomainFile = @"ReCapFileErrorDomain";

/* GUESS: types and values are unknown. */
RECAP_EXPORT const char *RCPLoggingSubsystem = "";
RECAP_EXPORT long _CLTLogLevel = 0;

/* GUESS: presence-only stubs. The result means nothing to a caller expecting a floating-point or struct return. */
RECAP_EXPORT void *DKDCenterRectOverRect(void) { return NULL; }
RECAP_EXPORT void *DKDRectWithSize(void) { return NULL; }
RECAP_EXPORT void *RCPCGImageBackedImageFromImage(void) { return NULL; }
RECAP_EXPORT void *RCPDataFromHexString(void) { return NULL; }
RECAP_EXPORT void *RCPHIDEventMatchingPredicate(void) { return NULL; }
RECAP_EXPORT void *RCPHIDEventTransformLocation(void) { return NULL; }
RECAP_EXPORT void *RCPLogPlayback(void) { return NULL; }
RECAP_EXPORT void *RCPLogWorkarounds(void) { return NULL; }
RECAP_EXPORT void *RCPMachDurationFromTimeInterval(void) { return NULL; }
RECAP_EXPORT void *RCPMachTimestampFromTimeInterval(void) { return NULL; }
RECAP_EXPORT void *RCPMediaTimingFunctionForInputType(void) { return NULL; }
RECAP_EXPORT void *RCPSetNonDecayingThreadPriority(void) { return NULL; }
RECAP_EXPORT void *RCPTimeIntervalFromMachDuration(void) { return NULL; }
RECAP_EXPORT void *RCPTimeIntervalFromMachTimestamp(void) { return NULL; }
RECAP_EXPORT void *_RCPActiveScreens(void) { return NULL; }
RECAP_EXPORT void *_RCPEventHIDDigitizerEventCountOfTouchingContacts(void) { return NULL; }
RECAP_EXPORT void *_RCPEventHIDEnumerateChildren(void) { return NULL; }
RECAP_EXPORT void *_updateEventPhase(void) { return NULL; }

/* Stub logging must not change the errno the caller sees. */
static void rcp_forward(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define RCP_FWD_CLASS(Cls) \
	RECAP_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv \
	{ \
		rcp_forward(self, inv); \
	} \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv \
	{ \
		rcp_forward(self, inv); \
	} \
	@end

RCP_FWD_CLASS(CLIArguments)
RCP_FWD_CLASS(CLTOption)
RCP_FWD_CLASS(CLTOptionParser)
RCP_FWD_CLASS(CLTTool)
RCP_FWD_CLASS(RCPCoreAnalyticsBackedAnalyticsEventSender)
RCP_FWD_CLASS(RCPDiscreteGestureSpec)
RCP_FWD_CLASS(RCPEvent)
RCP_FWD_CLASS(RCPEventAction)
RCP_FWD_CLASS(RCPEventDeliveryServicePool)
RCP_FWD_CLASS(RCPEventEnvironment)
RCP_FWD_CLASS(RCPEventScreen)
RCP_FWD_CLASS(RCPEventSenderProperties)
RCP_FWD_CLASS(RCPEventStream)
RCP_FWD_CLASS(RCPEventTrack)
RCP_FWD_CLASS(RCPFilePath)
RCP_FWD_CLASS(RCPGlobalPositionEvent)
RCP_FWD_CLASS(RCPInlinePlayer)
RCP_FWD_CLASS(RCPMovie)
RCP_FWD_CLASS(RCPNICHIDClientManager)
RCP_FWD_CLASS(RCPNaturalInputCollectionEvent)
RCP_FWD_CLASS(RCPNaturalInputCollectionEventStream)
RCP_FWD_CLASS(RCPNaturalInputCollectionManipulator)
RCP_FWD_CLASS(RCPNaturalInputCollectionSelection)
RCP_FWD_CLASS(RCPPlayer)
RCP_FWD_CLASS(RCPPlayerDisplayLinkWaiter)
RCP_FWD_CLASS(RCPPlayerPlaybackOptions)
RCP_FWD_CLASS(RCPPointerTrackingChildEventStream)
RCP_FWD_CLASS(RCPRecorder)
RCP_FWD_CLASS(RCPRecorderConfig)
RCP_FWD_CLASS(RCPScrollEventStream)
RCP_FWD_CLASS(RCPStdinEventStreamGenerator)
RCP_FWD_CLASS(RCPSyntheticFluidSwipeEventStream)
RCP_FWD_CLASS(RCPTimelineView)
RCP_FWD_CLASS(RCPTraceLayer)
RCP_FWD_CLASS(RCPVirtualHIDService)
RCP_FWD_CLASS(RCPVizualizerView)
RCP_FWD_CLASS(_RCPEventDigitizerStreamState)
RCP_FWD_CLASS(RCPEventStreamRecorder)
RCP_FWD_CLASS(RCPSyntheticEventStream)
RCP_FWD_CLASS(_RCPEventActionSetPointerLocation)
