// Copyright (C) 2026 Darling Developers
//
// Guest test: MetricKitSource.framework exports MXSourceManager with
// +sharedManager singleton and forwards unimplemented selectors safely.
#import <MetricKitSource/MetricKitSource.h>
#include <stdio.h>

@interface MXSourceManager (DarlingStubTest)
+ (id)darlingStubClassProbe;
+ (id)darlingStubClassProbeWithArg:(id)arg second:(id)second;
- (id)darlingStubInstanceProbe;
- (id)darlingStubInstanceProbeWithArg:(id)arg second:(id)second;
@end

int main(void)
{
	@autoreleasepool {
		int failures = 0;
		Class linkedCls = [MXSourceManager class];
		Class cls = NSClassFromString(@"MXSourceManager");
		if (linkedCls == Nil || cls != linkedCls) {
			printf("FAIL MXSourceManager class lookup failed (%p, %p)\n", (void *)linkedCls, (void *)cls);
			failures++;
		} else {
			printf("PASS MXSourceManager class resolved\n");
			if ([cls respondsToSelector:@selector(darlingStubClassProbe)] ||
			    [cls respondsToSelector:@selector(darlingStubClassProbeWithArg:second:)]) {
				printf("FAIL class respondsToSelector unexpectedly returned YES for stub\n");
				failures++;
			}
			MXSourceManager *m1 = [MXSourceManager sharedManager];
			MXSourceManager *m2 = [MXSourceManager sharedManager];
			if (m1 == nil || m1 != m2) {
				printf("FAIL +sharedManager singleton invalid (%p, %p)\n", (void *)m1, (void *)m2);
				failures++;
			} else {
				printf("PASS MXSourceManager +sharedManager returned singleton\n");
				if ([m1 respondsToSelector:@selector(darlingStubInstanceProbe)] ||
				    [m1 respondsToSelector:@selector(darlingStubInstanceProbeWithArg:second:)]) {
					printf("FAIL sharedManager respondsToSelector unexpectedly returned YES for stub\n");
					failures++;
				}
				if ([m1 darlingStubInstanceProbe] != nil ||
				    [m1 darlingStubInstanceProbeWithArg:@"x" second:@"y"] != nil) {
					printf("FAIL sharedManager stub forwarding returned non-nil\n");
					failures++;
				}
			}
			id inst = [[cls alloc] init];
			if (inst == nil) {
				printf("FAIL [[MXSourceManager alloc] init] returned nil\n");
				failures++;
			} else {
				id cRet = [cls darlingStubClassProbe];
				id cArgRet = [cls darlingStubClassProbeWithArg:@"a" second:@"b"];
				id iRet = [inst darlingStubInstanceProbe];
				id iArgRet = [inst darlingStubInstanceProbeWithArg:@"a" second:@"b"];
				if (cRet != nil || cArgRet != nil || iRet != nil || iArgRet != nil) {
					printf("FAIL stub forwarding returned non-nil (%p, %p, %p, %p)\n",
						(void *)cRet, (void *)cArgRet, (void *)iRet, (void *)iArgRet);
					failures++;
				} else {
					printf("PASS MXSourceManager alloc/init and 0/2-arg stub forwarding\n");
				}
				[inst release];
			}
		}
		printf("%d failure(s)\n", failures);
		return failures == 0 ? 0 : 1;
	}
}
