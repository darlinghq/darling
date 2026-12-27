// CFLAGS: -Isrc/private-frameworks/AppleMediaServices/include -framework Foundation -F/System/Library/PrivateFrameworks -framework AppleMediaServices -lobjc
// Copyright (C) 2026 Darling Developers
//
// Guest test: AppleMediaServices.framework exports AMSBag and
// forwards unimplemented selectors safely via DarlingStubForwardInvocation.
#import <AppleMediaServices/AppleMediaServices.h>
#include <stdio.h>

@interface AMSBagValue (DarlingStubTest)
+ (id)darlingStubClassProbeWithArg:(id)arg second:(id)second;
- (id)darlingStubInstanceProbe;
@end

@interface AMSBag (DarlingStubTest)
+ (id)darlingStubClassProbe;
+ (id)darlingStubClassProbeWithArg:(id)arg second:(id)second;
- (id)darlingStubInstanceProbe;
- (id)darlingStubInstanceProbeWithArg:(id)arg second:(id)second;
@end

int main(void)
{
	@autoreleasepool {
		int failures = 0;
		Class linkedCls = [AMSBag class];
		Class cls = NSClassFromString(@"AMSBag");
		if (linkedCls == Nil || cls != linkedCls) {
			printf("FAIL AMSBag class lookup failed (%p, %p)\n", (void *)linkedCls, (void *)cls);
			failures++;
		} else {
			printf("PASS AMSBag class resolved\n");
			if ([cls respondsToSelector:@selector(darlingStubClassProbe)] ||
			    [cls respondsToSelector:@selector(darlingStubClassProbeWithArg:second:)]) {
				printf("FAIL class respondsToSelector unexpectedly returned YES for stub\n");
				failures++;
			}
			id inst = [[cls alloc] init];
			if (inst == nil) {
				printf("FAIL [[AMSBag alloc] init] returned nil\n");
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
					printf("PASS AMSBag alloc/init and 0/2-arg stub forwarding\n");
				}
				if ([AMSBagValue darlingStubClassProbeWithArg:@"a" second:@"b"] != nil || [[AMSBagValue new] darlingStubInstanceProbe] != nil) {
					printf("FAIL AMSBagValue stub forwarding returned non-nil\n");
					failures++;
				} else {
					printf("PASS AMSBagValue stub forwarding\n");
				}
				[inst release];
			}
		}
		NSString *const names[] = { @"Array", @"Bool", @"Double", @"Integer", @"String", @"URL", @"Dictionary", nil };
		for (NSUInteger i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
			NSString *name = NSStringFromBagValueType(i);
			if (name != names[i] && ![name isEqualToString:names[i]]) {
				printf("FAIL NSStringFromBagValueType(%lu) = %s\n", (unsigned long)i, [name UTF8String]);
				failures++;
			}
		}
		if (AMSLookupMaximumBatchSize != 50) {
			printf("FAIL AMSLookupMaximumBatchSize = %ld\n", (long)AMSLookupMaximumBatchSize);
			failures++;
		}
		printf("%d failure(s)\n", failures);
		return failures == 0 ? 0 : 1;
	}
}
