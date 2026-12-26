// CFLAGS: -fobjc-arc -framework Foundation
/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Darling Developers
 *
 * RBSAcquisitionCompletionAttribute, as it behaves on macOS 26.7.3.
 */
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

@interface Attribute : NSObject <NSCopying>
+ (Attribute *)attributeWithCompletionPolicy:(NSUInteger)policy;
- (NSUInteger)policy;
@end

static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

int main(void)
{
	@autoreleasepool {
		dlopen("/System/Library/PrivateFrameworks/RunningBoardServices.framework/Versions/A/RunningBoardServices", RTLD_NOW);
		Class attribute = NSClassFromString(@"RBSAcquisitionCompletionAttribute");
		CHECK(attribute != Nil);
		Attribute *validation = [attribute attributeWithCompletionPolicy:0], *application = [attribute attributeWithCompletionPolicy:1];
		CHECK(validation.policy == 0 && application.policy == 1);
		CHECK([[attribute attributeWithCompletionPolicy:2] policy] == 0 && [[attribute attributeWithCompletionPolicy:257] policy] == 0);
		CHECK([validation isEqual:[attribute attributeWithCompletionPolicy:0]] && validation.hash == [[attribute attributeWithCompletionPolicy:0] hash]);
		CHECK(![validation isEqual:application] && ![validation isEqual:@0]);
		CHECK([[application copy] isEqual:application]);
		CHECK([validation.description isEqual:@"<RBSAcquisitionCompletionAttribute| policy:AfterValidation>"]);
		CHECK([application.description isEqual:@"<RBSAcquisitionCompletionAttribute| policy:AfterApplication>"]);
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
