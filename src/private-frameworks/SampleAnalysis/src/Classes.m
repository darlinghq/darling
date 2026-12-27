// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

// Answers every message it does not implement with a zero result and reports it to libdarlingstubs.
#define STUBGEN_CLASS_IMPL(name) \
	@implementation name \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocationLogged(self, anInvocation); \
	} \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocationLogged(self, anInvocation); \
	} \
	@end

@interface SAAuxiliaryData : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAAuxiliaryData)
@interface SABinary : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SABinary)
@interface SABinaryLoadInfo : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SABinaryLoadInfo)
@interface SABinaryLocator : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SABinaryLocator)
@interface SABlockingInfo : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SABlockingInfo)
@interface SABootInfo : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SABootInfo)
@interface SACallTree : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SACallTree)
@interface SACallTreeFrame : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SACallTreeFrame)
@interface SACallTreeNode : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SACallTreeNode)
@interface SADependencyGraphNode : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SADependencyGraphNode)
@interface SADependencyGraphTaskNode : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SADependencyGraphTaskNode)
@interface SADispatchQueue : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SADispatchQueue)
@interface SADispatchQueueState : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SADispatchQueueState)
@interface SAExclave : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAExclave)
@interface SAExecutableCallTree : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAExecutableCallTree)
@interface SAFanSpeed : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAFanSpeed)
@interface SAFrame : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAFrame)
@interface SAHIDEvent : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAHIDEvent)
@interface SAHIDStep : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAHIDStep)
@interface SAIOEvent : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAIOEvent)
@interface SAInstruction : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAInstruction)
@interface SAKPerfTrigger : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAKPerfTrigger)
@interface SAKernelCache : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAKernelCache)
@interface SALostPerfEvent : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SALostPerfEvent)
@interface SAMSTypeStats : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAMSTypeStats)
@interface SAMemoryPressureEvent : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAMemoryPressureEvent)
@interface SAMicrostackshotInfo : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAMicrostackshotInfo)
@interface SAMicrostackshotStatistics : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAMicrostackshotStatistics)
@interface SAModel : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAModel)
@interface SAModelExecution : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAModelExecution)
@interface SAModelLoadedChange : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAModelLoadedChange)
@interface SANANDGarbageCollectionEvent : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SANANDGarbageCollectionEvent)
@interface SAPowerModeTransition : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAPowerModeTransition)
@interface SASamplePrintOptions : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SASamplePrintOptions)
@interface SASamplePrinter : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SASamplePrinter)
@interface SASampleStore : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SASampleStore)
@interface SASegment : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SASegment)
@interface SASharedCache : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SASharedCache)
@interface SASourceInfo : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SASourceInfo)
@interface SASwiftTask : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SASwiftTask)
@interface SASwiftTaskState : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SASwiftTaskState)
@interface SASymbol : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SASymbol)
@interface SATask : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SATask)
@interface SATaskCallTree : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SATaskCallTree)
@interface SATaskState : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SATaskState)
@interface SATaskThreadCallTrees : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SATaskThreadCallTrees)
@interface SAThread : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAThread)
@interface SAThreadCallTree : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAThreadCallTree)
@interface SAThreadState : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAThreadState)
@interface SATimeRange : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SATimeRange)
@interface SATimestamp : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SATimestamp)
@interface SATurnstileInfo : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SATurnstileInfo)
@interface SAWaitInfo : NSObject {
}
@end
STUBGEN_CLASS_IMPL(SAWaitInfo)
