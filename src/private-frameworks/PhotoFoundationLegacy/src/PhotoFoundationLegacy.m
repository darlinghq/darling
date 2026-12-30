// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <CoreMedia/CoreMedia.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known.
DARLING_STUB_CLASS(PFAction)
DARLING_STUB_SUBCLASS(PFActionGroup, PFAction)
DARLING_STUB_CLASS(PFBackgroundServiceManager)
DARLING_STUB_CLASS(PFBackgroundServiceManagerCategory)
DARLING_STUB_CLASS(PFBlockControl)
DARLING_STUB_CLASS(PFBookmarkCoordinator)
DARLING_STUB_CLASS(PFCache)
DARLING_STUB_CLASS(PFCachePolicy)
DARLING_STUB_SUBCLASS(PFCacheApproximateLRUMaximumCountPolicy, PFCachePolicy)
DARLING_STUB_CLASS(PFCanceler)
DARLING_STUB_CLASS(PFCancelerObserver)
DARLING_STUB_CLASS(PFChecksum)
DARLING_STUB_CLASS(PFDateRangeStringRepresentationController)
DARLING_STUB_CLASS(PFInitialization)
DARLING_STUB_SUBCLASS(PFDeferredInitialization, PFInitialization)
DARLING_STUB_SUBCLASS(PFInitializationWorkItemTrigger, PFInitialization)
DARLING_STUB_SUBCLASS(PFDeferredInitializationTrigger, PFInitializationWorkItemTrigger)
DARLING_STUB_CLASS(PFMulticaster)
DARLING_STUB_SUBCLASS(PFDirectMessagingMulticaster, PFMulticaster)
DARLING_STUB_CLASS(PFDispatchQueue)
DARLING_STUB_CLASS(PFDispatchQueueExtension)
DARLING_STUB_SUBCLASS(PFDispatchQueueClearingExtension, PFDispatchQueueExtension)
DARLING_STUB_SUBCLASS(PFDispatchQueueRunBlockExtension, PFDispatchQueueExtension)
DARLING_STUB_CLASS(PFFile)
DARLING_STUB_CLASS(PFInitializationWorkItem)
DARLING_STUB_CLASS(PFLogger)
DARLING_STUB_CLASS(PFNotification)
DARLING_STUB_CLASS(PFSandboxEnvironment)
DARLING_STUB_SUBCLASS(PFSerialQueue, PFDispatchQueue)
DARLING_STUB_CLASS(PFStateMachine)
DARLING_STUB_CLASS(PFStateMachineGraph)
DARLING_STUB_CLASS(PFStateMachineNode)
DARLING_STUB_CLASS(PFString)
DARLING_STUB_CLASS(PFTimeIntervalCoalescer)
DARLING_STUB_CLASS(PFURLEventHandler)
DARLING_STUB_CLASS(PFUtilities)
DARLING_STUB_SUBCLASS(PFUtilityAction, PFAction)
DARLING_STUB_CLASS_OF(PFUuidData, NSData)
DARLING_STUB_CLASS(PFWeakContainer)
DARLING_STUB_SUBCLASS(PFWeakHash, PFWeakContainer)
DARLING_STUB_CLASS(PFWorkBatch)
DARLING_STUB_CLASS(PFWorkContext)

EXPORT NSString *const PFWorkContextWasAddedNotificationName = @"PFWorkContextWasAddedNotificationName";
EXPORT NSString *const PFWorkContextWasRemovedNotificationName = @"PFWorkContextWasRemovedNotificationName";
EXPORT NSString *const PFWorkContextWasUpdatedNotificationName = @"PFWorkContextWasUpdatedNotificationName";

EXPORT const NSTimeInterval PFDateRangeStringRepresentationControllerNonExpiringTimeInterval = -1;

// GUESS: never for more than 1e9 seconds, which may not fit into a dispatch_time_t
EXPORT dispatch_time_t pf_dispatch_seconds(double seconds)
{
	if (seconds > 1e9) return DISPATCH_TIME_FOREVER;
	return dispatch_time(DISPATCH_TIME_NOW, (int64_t)(seconds * NSEC_PER_SEC));
}

EXPORT void PF_runOnce(dispatch_once_t *token, dispatch_block_t block)
{
	dispatch_once(token, block);
}

// GUESS: the common modes, here and in the next function
EXPORT void PFMainRunLoopPerformAsync(dispatch_block_t block)
{
	CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, block);
	CFRunLoopWakeUp(CFRunLoopGetMain());
}

EXPORT void PFMainRunLoopPerformAfter(NSTimeInterval delay, dispatch_block_t block)
{
	CFRunLoopTimerRef timer = CFRunLoopTimerCreateWithHandler(NULL, CFAbsoluteTimeGetCurrent() + delay, 0, 0, 0, ^(CFRunLoopTimerRef fired) { block(); });
	CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopCommonModes);
	CFRelease(timer);
}

// GUESS: the text of times that are not valid or not finite
static NSString *describeTime(CMTime time)
{
	if (!CMTIME_IS_NUMERIC(time)) return @"{INVALID}";
	return [NSString stringWithFormat:@"{%lld/%d = %.3f}", (long long)time.value, (int)time.timescale, CMTimeGetSeconds(time)];
}

EXPORT NSString *PFCMTimeRangeDescription(CMTimeRange range)
{
	return [NSString stringWithFormat:@"{%@, %@}", describeTime(range.start), describeTime(range.duration)];
}

// Stubs: the arguments and results are not known.
EXPORT void *PFInitializationSetAdditionalClasses(void)
{
	NSLog(@"STUB: PFInitializationSetAdditionalClasses does nothing");
	return NULL;
}

// It may write into a buffer of the caller, which stays as it is here.
EXPORT void *_PFThreadName(void)
{
	NSLog(@"STUB: _PFThreadName returns nothing");
	return NULL;
}
