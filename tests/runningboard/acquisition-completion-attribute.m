/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Darling Developers
 *
 * Guest test: RBSAcquisitionCompletionAttribute exists and is an RBSAttribute that copies like one.
 */
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/Library/PrivateFrameworks/RunningBoardServices.framework/Versions/A/RunningBoardServices", RTLD_NOW)) {
			fprintf(stderr, "%s\n", dlerror());
			return 2;
		}
		Class cls = NSClassFromString(@"RBSAcquisitionCompletionAttribute");
		Class base = NSClassFromString(@"RBSAttribute");
		if (!cls || !base || class_getSuperclass(cls) != base) {
			printf("FAIL class or superclass\n");
			return 3;
		}
		id attribute = [[[cls alloc] init] autorelease];
		id copy = [[attribute copy] autorelease];
		if (!attribute || !copy || ![copy isKindOfClass:cls]) {
			printf("FAIL alloc/init/copy\n");
			return 4;
		}
		printf("PASS RBSAcquisitionCompletionAttribute\n");
		return 0;
	}
}
