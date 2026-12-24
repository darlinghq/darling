// CFLAGS: -framework Foundation -F/System/Library/PrivateFrameworks -framework CPMS -lobjc
// Copyright (C) 2026 Darling Developers
//
// Guest test: CPMS.framework exports probed CFString constants, writable
// suppressAssert, and NSObject-forwarding classes matching probed sizes.
#import <CPMS/CPMS.h>
#import <objc/runtime.h>
#include <stdio.h>

@interface CPMSAgent (DarlingStubTest)
+ (id)darlingStubClassProbe;
+ (id)darlingStubClassProbeWithArg:(id)arg second:(id)second;
- (id)darlingStubInstanceProbe;
- (id)darlingStubInstanceProbeWithArg:(id)arg second:(id)second;
@end
@interface CPMSClientDescription (DarlingStubTest)
+ (id)darlingStubClassProbe;
+ (id)darlingStubClassProbeWithArg:(id)arg second:(id)second;
- (id)darlingStubInstanceProbe;
- (id)darlingStubInstanceProbeWithArg:(id)arg second:(id)second;
@end
@interface CPMSStateReader (DarlingStubTest)
+ (id)darlingStubClassProbe;
+ (id)darlingStubClassProbeWithArg:(id)arg second:(id)second;
- (id)darlingStubInstanceProbe;
- (id)darlingStubInstanceProbeWithArg:(id)arg second:(id)second;
@end

static int checkStringConst(const char *label, NSString *actual, NSString *expected)
{
	if (actual == nil || ![actual isEqualToString:expected]) {
		printf("FAIL %s: expected %s, got %s\n",
			label, [expected UTF8String], actual ? [actual UTF8String] : "(nil)");
		return 1;
	}
	return 0;
}

static int checkStubClass(Class linkedCls, NSString *name, size_t expectedSize)
{
	int failures = 0;
	Class cls = NSClassFromString(name);
	if (linkedCls == Nil || cls != linkedCls) {
		printf("FAIL %s class lookup failed (%p, %p)\n", [name UTF8String], (void *)linkedCls, (void *)cls);
		return 1;
	}
	if (class_getSuperclass(cls) != [NSObject class]) {
		printf("FAIL %s superclass is %s, expected NSObject\n",
			[name UTF8String], class_getName(class_getSuperclass(cls)));
		failures++;
	}
#if __LP64__
	size_t actualSize = class_getInstanceSize(cls);
	if (actualSize != expectedSize) {
		printf("FAIL %s instance size %zu, expected %zu\n",
			[name UTF8String], actualSize, expectedSize);
		failures++;
	}
#else
	(void)expectedSize;
#endif
	if ([cls respondsToSelector:@selector(darlingStubClassProbe)] ||
	    [cls respondsToSelector:@selector(darlingStubClassProbeWithArg:second:)]) {
		printf("FAIL %s class respondsToSelector unexpectedly YES\n", [name UTF8String]);
		failures++;
	}
	id inst = [[cls alloc] init];
	if (inst == nil) {
		printf("FAIL [[%s alloc] init] returned nil\n", [name UTF8String]);
		return failures + 1;
	}
	if ([inst respondsToSelector:@selector(darlingStubInstanceProbe)] ||
	    [inst respondsToSelector:@selector(darlingStubInstanceProbeWithArg:second:)]) {
		printf("FAIL %s instance respondsToSelector unexpectedly YES\n", [name UTF8String]);
		failures++;
	}
	id cRet = [cls performSelector:@selector(darlingStubClassProbe)];
	id cArgRet = [cls performSelector:@selector(darlingStubClassProbeWithArg:second:) withObject:@"a" withObject:@"b"];
	id iRet = [inst performSelector:@selector(darlingStubInstanceProbe)];
	id iArgRet = [inst performSelector:@selector(darlingStubInstanceProbeWithArg:second:) withObject:@"a" withObject:@"b"];
	if (cRet != nil || cArgRet != nil || iRet != nil || iArgRet != nil) {
		printf("FAIL %s stub forwarding returned non-nil (%p, %p, %p, %p)\n",
			[name UTF8String], (void *)cRet, (void *)cArgRet, (void *)iRet, (void *)iArgRet);
		failures++;
	}
	[inst release];
	return failures;
}

int main(void)
{
	@autoreleasepool {
		int failures = 0;
		failures += checkStringConst("CPMSErrorDomain", CPMSErrorDomain, @"CPMSErrorDomain");
		failures += checkStringConst("kCPMSPowerTimeScale100ms", kCPMSPowerTimeScale100ms, @"cpms_ts_100");
		failures += checkStringConst("kCPMSPowerTimeScale1s", kCPMSPowerTimeScale1s, @"cpms_ts_1000");
		failures += checkStringConst("kCPMSPowerTimeScaleInstantaneous", kCPMSPowerTimeScaleInstantaneous, @"cpms_ts_i");
		failures += checkStringConst("kCPMSPowerTimeScaleThermal", kCPMSPowerTimeScaleThermal, @"cpms_ts_thermal");
		failures += checkStringConst("kPPMBatteryModelStepBaseDurationStr", kPPMBatteryModelStepBaseDurationStr, @"cpms_Tb");
		failures += checkStringConst("kPPMBatteryModelStepBaseStr", kPPMBatteryModelStepBaseStr, @"cpms_Pb");
		failures += checkStringConst("kPPMBatteryModelStepPulseDurationStr", kPPMBatteryModelStepPulseDurationStr, @"cpms_Tp");
		failures += checkStringConst("kPPMBatteryModelStepPulseStr", kPPMBatteryModelStepPulseStr, @"cpms_Pp");
		failures += checkStringConst("kPPMBatteryModelStepSpikeDurationStr", kPPMBatteryModelStepSpikeDurationStr, @"cpms_Ts");
		failures += checkStringConst("kPPMBatteryModelStepSpikeStr", kPPMBatteryModelStepSpikeStr, @"cpms_Ps");
		failures += checkStringConst("kPPMBatteryModelStepUVLODurationStr", kPPMBatteryModelStepUVLODurationStr, @"cpms_Tu");
		failures += checkStringConst("kPPMBatteryModelStepUVLOStr", kPPMBatteryModelStepUVLOStr, @"cpms_Pu");

		volatile int *suppressPtr = &suppressAssert;
		int savedSuppress = *suppressPtr;
		int probe = savedSuppress ^ 1;
		*suppressPtr = probe;
		if (*suppressPtr != probe) {
			printf("FAIL suppressAssert write did not stick\n");
			failures++;
		}
		*suppressPtr = savedSuppress;
		if (*suppressPtr != savedSuppress) {
			printf("FAIL suppressAssert restore failed\n");
			failures++;
		}

		failures += checkStubClass([CPMSAgent class], @"CPMSAgent", 56);
		failures += checkStubClass([CPMSClientDescription class], @"CPMSClientDescription", 48);
		failures += checkStubClass([CPMSStateReader class], @"CPMSStateReader", 8);

		printf("%d failure(s)\n", failures);
		return failures == 0 ? 0 : 1;
	}
}
