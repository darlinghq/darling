// Copyright (C) 2026 Darling Developers
//
// Guest test: BaseBoard.framework exports demanded classes and
// forwards unimplemented selectors safely via DarlingStubForwardInvocation.
#import <BaseBoard/BaseBoard.h>
#include <stdio.h>

@interface BSAuditToken (DarlingStubTest)
+ (id)darlingStubClassProbe;
+ (id)darlingStubClassProbeWithArg:(id)arg second:(id)second;
- (id)darlingStubInstanceProbe;
- (id)darlingStubInstanceProbeWithArg:(id)arg second:(id)second;
@end
@interface BSObjCProtocol (DarlingStubTest)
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
		printf("FAIL %s class lookup failed (%p, %p)\n", [name UTF8String], (void *)linkedCls, (void *)cls);
		return 1;
	}
	printf("PASS %s class resolved\n", [name UTF8String]);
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
	} else {
		printf("PASS %s alloc/init and 0/2-arg stub forwarding\n", [name UTF8String]);
	}
	[inst release];
	return failures;
}

int main(void)
{
	@autoreleasepool {
		int failures = 0;
		failures += checkStubClass([BSAuditToken class], @"BSAuditToken");
		failures += checkStubClass([BSObjCProtocol class], @"BSObjCProtocol");
		printf("%d failure(s)\n", failures);
		return failures == 0 ? 0 : 1;
	}
}
