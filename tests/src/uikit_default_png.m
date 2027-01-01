// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// UIKit: private +[UIApplication shouldMakeUIForDefaultPNG]. No window is needed.
// Not yet directly measured on macOS 26; verifies the class method returns NO.
#import <UIKit/UIKit.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

@interface UIApplication (PrivateDefaultPNG)
+ (BOOL)shouldMakeUIForDefaultPNG;
@end

@interface TestDefaultPNGApplication : UIApplication
@end
@implementation TestDefaultPNGApplication
@end

static int failures;

static void expect(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		failures++;
}

int main(void)
{
	@autoreleasepool {
		SEL sel = @selector(shouldMakeUIForDefaultPNG);
		expect([UIApplication respondsToSelector:sel], "UIApplication respondsToSelector:shouldMakeUIForDefaultPNG");
		if (![UIApplication respondsToSelector:sel]) {
			puts("FAIL");
			return 1;
		}
		expect([UIApplication shouldMakeUIForDefaultPNG] == NO,
			"+[UIApplication shouldMakeUIForDefaultPNG] returns NO");
		expect([TestDefaultPNGApplication respondsToSelector:sel]
			&& [TestDefaultPNGApplication shouldMakeUIForDefaultPNG] == NO,
			"UIApplication subclass inherits +shouldMakeUIForDefaultPNG returning NO");

		Method m = class_getClassMethod([UIApplication class], sel);
		expect(m != NULL, "class_getClassMethod finds shouldMakeUIForDefaultPNG");
		if (m != NULL) {
			char retType[16] = {0};
			method_getReturnType(m, retType, sizeof(retType));
			expect(strcmp(retType, @encode(BOOL)) == 0, "return type encodes as BOOL");
			expect(method_getNumberOfArguments(m) == 2, "takes no explicit arguments");
#ifdef DARLING
			Dl_info info = {0};
			IMP imp = method_getImplementation(m);
			expect(imp != NULL && dladdr((const void *)imp, &info) != 0
				&& info.dli_fname != NULL && strstr(info.dli_fname, "UIKitCore.framework/") != NULL,
				"IMP lives in UIKitCore.framework");
#endif
		}
	}
	puts(failures ? "FAIL" : "PASS");
	return failures != 0;
}
