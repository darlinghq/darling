/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Darling Developers
 *
 * Guest test: RBSAcquisitionCompletionAttribute resolves by name (superclass and initialisers are unprobed, see P10).
 */
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/Library/PrivateFrameworks/RunningBoardServices.framework/Versions/A/RunningBoardServices", RTLD_NOW)) {
			fprintf(stderr, "%s\n", dlerror());
			return 2;
		}
		Class cls = NSClassFromString(@"RBSAcquisitionCompletionAttribute");
		if (!cls) {
			printf("FAIL class lookup\n");
			return 3;
		}
		printf("PASS RBSAcquisitionCompletionAttribute\n");
		return 0;
	}
}
