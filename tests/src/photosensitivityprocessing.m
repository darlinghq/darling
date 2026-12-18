// Copyright (C) 2026 Darling Developers
//
// Guest test: PhotosensitivityProcessing.framework exports PSEVideoProcessor and
// forwards unimplemented selectors safely via DarlingStubForwardInvocation.
#import <PhotosensitivityProcessing/PhotosensitivityProcessing.h>
#include <stdio.h>

@interface PSEVideoProcessor (DarlingStubTest)
+ (id)darlingStubClassProbe;
+ (id)darlingStubClassProbeWithArg:(id)arg second:(id)second;
- (id)darlingStubInstanceProbe;
- (id)darlingStubInstanceProbeWithArg:(id)arg second:(id)second;
@end

int main(void)
{
	@autoreleasepool {
		int failures = 0;
		Class linkedCls = [PSEVideoProcessor class];
		Class cls = NSClassFromString(@"PSEVideoProcessor");
		if (linkedCls == Nil || cls != linkedCls) {
			printf("FAIL PSEVideoProcessor class lookup failed (%p, %p)\n", (void *)linkedCls, (void *)cls);
			failures++;
		} else {
			printf("PASS PSEVideoProcessor class resolved\n");
			if ([cls respondsToSelector:@selector(darlingStubClassProbe)] ||
			    [cls respondsToSelector:@selector(darlingStubClassProbeWithArg:second:)]) {
				printf("FAIL class respondsToSelector unexpectedly returned YES for stub\n");
				failures++;
			}
			id inst = [[cls alloc] init];
			if (inst == nil) {
				printf("FAIL [[PSEVideoProcessor alloc] init] returned nil\n");
				failures++;
			} else {
				if ([inst respondsToSelector:@selector(darlingStubInstanceProbe)] ||
				    [inst respondsToSelector:@selector(darlingStubInstanceProbeWithArg:second:)]) {
					printf("FAIL instance respondsToSelector unexpectedly returned YES for stub\n");
					failures++;
				}
				id cRet = [cls darlingStubClassProbe];
				id cArgRet = [cls darlingStubClassProbeWithArg:@"a" second:@"b"];
				id iRet = [inst darlingStubInstanceProbe];
				id iArgRet = [inst darlingStubInstanceProbeWithArg:@"a" second:@"b"];
				if (cRet != nil || cArgRet != nil || iRet != nil || iArgRet != nil) {
					printf("FAIL stub forwarding returned non-nil (%p, %p, %p, %p)\n",
						(void *)cRet, (void *)cArgRet, (void *)iRet, (void *)iArgRet);
					failures++;
				} else {
					printf("PASS PSEVideoProcessor alloc/init and 0/2-arg stub forwarding\n");
				}
				[inst release];
			}
		}
		printf("%d failure(s)\n", failures);
		return failures == 0 ? 0 : 1;
	}
}
