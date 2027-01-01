/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling minimal forwarding-stub contract for CoreKDL.framework
   only (MRC): static class binding, NSClassFromString lookup, NSObject
   superclass (GUESS), respondsToSelector: == NO, alloc/init/release, and
   0-arg / 2-arg forwarded class and instance calls returning nil.
   This does NOT verify real macOS runtime semantics or instance sizes. */

#import <CoreKDL/CoreKDL.h>
#import <objc/runtime.h>
#include <stdio.h>

@interface CoreKDL (DarlingStubTest)
+ (id)darlingStubClassProbe;
+ (id)darlingStubClassProbeWithArg:(id)arg second:(id)second;
- (id)darlingStubInstanceProbe;
- (id)darlingStubInstanceProbeWithArg:(id)arg second:(id)second;
@end

@interface CoreKDLKext (DarlingStubTest)
+ (id)darlingStubClassProbe;
+ (id)darlingStubClassProbeWithArg:(id)arg second:(id)second;
- (id)darlingStubInstanceProbe;
- (id)darlingStubInstanceProbeWithArg:(id)arg second:(id)second;
@end

static int checkStubClass(Class linkedCls, NSString *name)
{
	int failures = 0;
	Class cls = NSClassFromString(name);
	if (linkedCls == Nil || cls != linkedCls) {
		printf("FAIL %s class lookup failed (%p, %p)\n",
			[name UTF8String], (void *)linkedCls, (void *)cls);
		return 1;
	}
	if (class_getSuperclass(cls) != [NSObject class]) {
		printf("FAIL %s superclass is %s, expected NSObject\n",
			[name UTF8String], class_getName(class_getSuperclass(cls)));
		++failures;
	}
	if ([cls respondsToSelector:@selector(darlingStubClassProbe)] ||
	    [cls respondsToSelector:@selector(darlingStubClassProbeWithArg:second:)]) {
		printf("FAIL %s class respondsToSelector unexpectedly YES\n", [name UTF8String]);
		++failures;
	}
	id inst = [[cls alloc] init];
	if (inst == nil) {
		printf("FAIL [[%s alloc] init] returned nil\n", [name UTF8String]);
		return failures + 1;
	}
	if ([inst respondsToSelector:@selector(darlingStubInstanceProbe)] ||
	    [inst respondsToSelector:@selector(darlingStubInstanceProbeWithArg:second:)]) {
		printf("FAIL %s instance respondsToSelector unexpectedly YES\n", [name UTF8String]);
		++failures;
	}
	id cRet = [cls performSelector:@selector(darlingStubClassProbe)];
	id cArgRet = [cls performSelector:@selector(darlingStubClassProbeWithArg:second:) withObject:@"a" withObject:@"b"];
	id iRet = [inst performSelector:@selector(darlingStubInstanceProbe)];
	id iArgRet = [inst performSelector:@selector(darlingStubInstanceProbeWithArg:second:) withObject:@"a" withObject:@"b"];
	if (cRet != nil || cArgRet != nil || iRet != nil || iArgRet != nil) {
		printf("FAIL %s stub forwarding returned non-nil (%p, %p, %p, %p)\n",
			[name UTF8String], (void *)cRet, (void *)cArgRet, (void *)iRet, (void *)iArgRet);
		++failures;
	}
	[inst release];
	return failures;
}

int main(void)
{
	@autoreleasepool {
		int failures = 0;
		failures += checkStubClass([CoreKDL class], @"CoreKDL");
		failures += checkStubClass([CoreKDLKext class], @"CoreKDLKext");
		if (failures != 0) {
			printf("FAIL CoreKDL: %d failure(s)\n", failures);
			return 1;
		}
		printf("PASS CoreKDL: 2/2 forwarding stub classes ok\n");
		return 0;
	}
}
