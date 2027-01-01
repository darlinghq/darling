/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef RECAP_H
#define RECAP_H

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

#ifndef RECAP_EXPORT
#define RECAP_EXPORT __attribute__((visibility("default")))
#endif

extern RECAP_EXPORT NSString * const kRPCEventStreamErrorDomainFile;

/* GUESS: real types unknown. */
extern RECAP_EXPORT const char *RCPLoggingSubsystem;
extern RECAP_EXPORT long _CLTLogLevel;

/* GUESS: presence-only stubs (signatures and behaviors unknown). */
RECAP_EXPORT void *DKDCenterRectOverRect(void), *DKDRectWithSize(void), *RCPCGImageBackedImageFromImage(void),
	*RCPDataFromHexString(void), *RCPHIDEventMatchingPredicate(void), *RCPHIDEventTransformLocation(void),
	*RCPLogPlayback(void), *RCPLogWorkarounds(void), *RCPMachDurationFromTimeInterval(void),
	*RCPMachTimestampFromTimeInterval(void), *RCPMediaTimingFunctionForInputType(void),
	*RCPSetNonDecayingThreadPriority(void), *RCPTimeIntervalFromMachDuration(void),
	*RCPTimeIntervalFromMachTimestamp(void), *_RCPActiveScreens(void),
	*_RCPEventHIDDigitizerEventCountOfTouchingContacts(void), *_RCPEventHIDEnumerateChildren(void),
	*_updateEventPhase(void);

RECAP_EXPORT @interface CLIArguments : NSObject @end
RECAP_EXPORT @interface CLTOption : NSObject @end
RECAP_EXPORT @interface CLTOptionParser : NSObject @end
RECAP_EXPORT @interface CLTTool : NSObject @end
RECAP_EXPORT @interface RCPCoreAnalyticsBackedAnalyticsEventSender : NSObject @end
RECAP_EXPORT @interface RCPDiscreteGestureSpec : NSObject @end
RECAP_EXPORT @interface RCPEvent : NSObject @end
RECAP_EXPORT @interface RCPEventAction : NSObject @end
RECAP_EXPORT @interface RCPEventDeliveryServicePool : NSObject @end
RECAP_EXPORT @interface RCPEventEnvironment : NSObject @end
RECAP_EXPORT @interface RCPEventScreen : NSObject @end
RECAP_EXPORT @interface RCPEventSenderProperties : NSObject @end
RECAP_EXPORT @interface RCPEventStream : NSObject @end
RECAP_EXPORT @interface RCPEventTrack : NSObject @end
RECAP_EXPORT @interface RCPFilePath : NSObject @end
RECAP_EXPORT @interface RCPGlobalPositionEvent : NSObject @end
RECAP_EXPORT @interface RCPInlinePlayer : NSObject @end
RECAP_EXPORT @interface RCPMovie : NSObject @end
RECAP_EXPORT @interface RCPNICHIDClientManager : NSObject @end
RECAP_EXPORT @interface RCPNaturalInputCollectionEvent : NSObject @end
RECAP_EXPORT @interface RCPNaturalInputCollectionEventStream : NSObject @end
RECAP_EXPORT @interface RCPNaturalInputCollectionManipulator : NSObject @end
RECAP_EXPORT @interface RCPNaturalInputCollectionSelection : NSObject @end
RECAP_EXPORT @interface RCPPlayer : NSObject @end
RECAP_EXPORT @interface RCPPlayerDisplayLinkWaiter : NSObject @end
RECAP_EXPORT @interface RCPPlayerPlaybackOptions : NSObject @end
RECAP_EXPORT @interface RCPPointerTrackingChildEventStream : NSObject @end
RECAP_EXPORT @interface RCPRecorder : NSObject @end
RECAP_EXPORT @interface RCPRecorderConfig : NSObject @end
RECAP_EXPORT @interface RCPScrollEventStream : NSObject @end
RECAP_EXPORT @interface RCPStdinEventStreamGenerator : NSObject @end
RECAP_EXPORT @interface RCPSyntheticFluidSwipeEventStream : NSObject @end
RECAP_EXPORT @interface RCPTimelineView : NSView @end
RECAP_EXPORT @interface RCPTraceLayer : CALayer @end
RECAP_EXPORT @interface RCPVirtualHIDService : NSObject @end
RECAP_EXPORT @interface RCPVizualizerView : NSView @end
RECAP_EXPORT @interface _RCPEventDigitizerStreamState : NSObject @end
RECAP_EXPORT @interface RCPEventStreamRecorder : RCPEventStream @end
RECAP_EXPORT @interface RCPSyntheticEventStream : RCPEventStream @end
RECAP_EXPORT @interface _RCPEventActionSetPointerLocation : RCPEventAction @end

#endif
