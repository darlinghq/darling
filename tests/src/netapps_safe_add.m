// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Tests -[NSMutableArray na_safeAddObject:] provided by NetAppsUtilities.
// Not yet measured on macOS (see NetAppsUtilities/PROVENANCE.md).
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
	if (ok) return;
	printf("FAIL: %s\n", what);
	failures++;
}

int main(void)
{
	@autoreleasepool {
		void *handle = dlopen("/System/Library/PrivateFrameworks/NetAppsUtilities.framework/NetAppsUtilities", RTLD_NOW);
		expect(handle != NULL, "dlopen NetAppsUtilities");
		if (!handle) {
			printf("FAIL: %s\nFAILED\n", dlerror());
			return 1;
		}

		Class mutArr = [NSMutableArray class];
		Class immArr = [NSArray class];
		SEL sel = @selector(na_safeAddObject:);
		expect([mutArr instancesRespondToSelector:sel], "NSMutableArray responds to na_safeAddObject:");
		Method m = class_getInstanceMethod(mutArr, sel);
		expect(m != NULL, "-[NSMutableArray na_safeAddObject:] registered");
		expect(class_getInstanceMethod(immArr, sel) == NULL,
			"na_safeAddObject: defined on NSMutableArray, not NSArray");
		if (m) {
			char ret[8] = {0}, arg2[8] = {0};
			method_getReturnType(m, ret, sizeof(ret));
			BOOL retOK = strcmp(ret, @encode(void)) == 0;
			BOOL argsOK = method_getNumberOfArguments(m) == 3;
			if (argsOK) {
				method_getArgumentType(m, 2, arg2, sizeof(arg2));
				argsOK = strcmp(arg2, @encode(id)) == 0;
			}
			expect(retOK, "na_safeAddObject: returns void");
			expect(argsOK, "na_safeAddObject: takes 1 id arg");
			Dl_info impInfo = {0}, fwInfo = {0};
			IMP imp = method_getImplementation(m);
			void *nauSym = dlsym(handle, "NAErrorDomain");
			expect(nauSym != NULL && dladdr((const void *)imp, &impInfo) != 0
				&& dladdr(nauSym, &fwInfo) != 0 && impInfo.dli_fbase == fwInfo.dli_fbase,
				"na_safeAddObject: IMP originates in NetAppsUtilities");
			if (retOK && argsOK) {
				NSMutableArray *arr = [NSMutableArray array];
				void (*call)(id, SEL, id) = (void (*)(id, SEL, id))objc_msgSend;
				call(arr, sel, nil);
				expect([arr count] == 0, "nil object ignored on empty array");
				call(arr, sel, @"first");
				expect([arr count] == 1 && [[arr objectAtIndex:0] isEqualToString:@"first"],
					"non-nil object appended");
				call(arr, sel, nil);
				expect([arr count] == 1 && [[arr objectAtIndex:0] isEqualToString:@"first"],
					"nil object ignored on non-empty array");
				call(arr, sel, @"second");
				call(arr, sel, [NSNull null]);
				expect([arr count] == 3
					&& [[arr objectAtIndex:1] isEqualToString:@"second"]
					&& [arr objectAtIndex:2] == [NSNull null],
					"subsequent non-nil objects including NSNull appended in order");
			}
		}
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
