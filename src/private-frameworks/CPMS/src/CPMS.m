/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CPMS/CPMS.h>
#import <darling-stub-forwarding.h>
#include <stdint.h>

NSString * const CPMSErrorDomain = @"CPMSErrorDomain";
NSString * const kCPMSPowerTimeScale100ms = @"cpms_ts_100";
NSString * const kCPMSPowerTimeScale1s = @"cpms_ts_1000";
NSString * const kCPMSPowerTimeScaleInstantaneous = @"cpms_ts_i";
NSString * const kCPMSPowerTimeScaleThermal = @"cpms_ts_thermal";
NSString * const kPPMBatteryModelStepBaseDurationStr = @"cpms_Tb";
NSString * const kPPMBatteryModelStepBaseStr = @"cpms_Pb";
NSString * const kPPMBatteryModelStepPulseDurationStr = @"cpms_Tp";
NSString * const kPPMBatteryModelStepPulseStr = @"cpms_Pp";
NSString * const kPPMBatteryModelStepSpikeDurationStr = @"cpms_Ts";
NSString * const kPPMBatteryModelStepSpikeStr = @"cpms_Ps";
NSString * const kPPMBatteryModelStepUVLODurationStr = @"cpms_Tu";
NSString * const kPPMBatteryModelStepUVLOStr = @"cpms_Pu";

// GUESS: writable data global (writable segment confirmed by guest dlsym probe; width/initial value unprobed).
int suppressAssert = 0;

@implementation CPMSAgent
#if __LP64__
{
	uint8_t _reserved[48];
}
#endif

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

@end

@implementation CPMSClientDescription
#if __LP64__
{
	uint8_t _reserved[40];
}
#endif

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

@end

@implementation CPMSStateReader

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

@end
