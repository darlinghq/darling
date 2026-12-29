// CFLAGS: -Isrc/private-frameworks/DataDetectors/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework DataDetectors -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <DataDetectors/DDActionsManager.h>
#include <dispatch/dispatch.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>

#if __has_feature(objc_arc)
#error "datadetectors_shared_manager.m must be compiled with MRC (-fno-objc-arc)"
#endif

int main(void)
{
	@autoreleasepool {
		if (![DDActionsManager respondsToSelector:@selector(sharedManager)]) {
			fprintf(stderr, "FAIL sharedManager selector missing\n");
			return 1;
		}
		DDActionsManager *resultsArr[8] = {0};
		DDActionsManager **results = resultsArr;
		dispatch_apply(8, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^(size_t idx) {
			results[idx] = [DDActionsManager sharedManager];
		});
		DDActionsManager *m1 = resultsArr[0];
		if (!m1 || ![m1 isKindOfClass:[DDActionsManager class]]) {
			fprintf(stderr, "FAIL sharedManager class/nil\n");
			return 1;
		}
		for (int i = 1; i < 8; ++i) {
			if (resultsArr[i] != m1) {
				fprintf(stderr, "FAIL sharedManager race\n");
				return 1;
			}
		}
		unsigned int ivc = 0;
		Ivar *iv = class_copyIvarList([DDActionsManager class], &ivc);
		free(iv);
		if (ivc != 0) {
			fprintf(stderr, "FAIL DDActionsManager ivars=%u\n", ivc);
			return 1;
		}
		if ([DDActionsManager performSelector:NSSelectorFromString(@"ddUnknownClassSel")] != nil ||
		    [m1 performSelector:NSSelectorFromString(@"ddUnknownForwardingSel")] != nil) {
			fprintf(stderr, "FAIL unknown selector forwarding\n");
			return 1;
		}
		printf("PASS: datadetectors_shared_manager\n");
		return 0;
	}
}
