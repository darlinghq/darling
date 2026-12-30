// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// UIKit: private +[UIView disableAnimation] and +[UIView enableAnimation].
// Not yet directly measured on macOS 26; verifies nestable counter, clamping,
// and suppression of Core Animation layer animations while disabled.
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

@interface UIView (PrivateDisableAnimation)
+ (void)disableAnimation;
+ (void)enableAnimation;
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
		SEL dis = @selector(disableAnimation);
		SEL ena = @selector(enableAnimation);
		expect([UIView respondsToSelector:dis], "UIView respondsToSelector:disableAnimation");
		expect([UIView respondsToSelector:ena], "UIView respondsToSelector:enableAnimation");
		if (![UIView respondsToSelector:dis] || ![UIView respondsToSelector:ena]) {
			puts("FAIL");
			return 1;
		}

		expect([UIView areAnimationsEnabled], "animations enabled by default");
		[UIView disableAnimation];
		expect(![UIView areAnimationsEnabled], "disableAnimation disables animations");
		[UIView enableAnimation];
		expect([UIView areAnimationsEnabled], "enableAnimation re-enables animations");

		[UIView disableAnimation];
		[UIView disableAnimation];
		[UIView enableAnimation];
		expect(![UIView areAnimationsEnabled], "nested disableAnimation stays disabled after one enableAnimation");
		[UIView enableAnimation];
		expect([UIView areAnimationsEnabled], "second enableAnimation restores animations");

		[UIView enableAnimation];
		expect([UIView areAnimationsEnabled], "extra enableAnimation stays enabled");
		[UIView disableAnimation];
		expect(![UIView areAnimationsEnabled], "extra enableAnimation did not underflow counter");
		[UIView enableAnimation];
		expect([UIView areAnimationsEnabled], "balanced enableAnimation restores animations");

		[UIView setAnimationsEnabled:NO];
		[UIView disableAnimation];
		[UIView enableAnimation];
		expect(![UIView areAnimationsEnabled], "enableAnimation does not override setAnimationsEnabled:NO");
		[UIView setAnimationsEnabled:YES];
		expect([UIView areAnimationsEnabled], "setAnimationsEnabled:YES restores animations");

		[UIView disableAnimation];
		[UIView setAnimationsEnabled:YES];
		expect(![UIView areAnimationsEnabled], "setAnimationsEnabled:YES does not clear disableAnimation");
		[UIView enableAnimation];
		expect([UIView areAnimationsEnabled], "enableAnimation restores animations after setAnimationsEnabled:YES");

		UIWindowScene *scene = [[UIWindowScene alloc] initWithSession:(id)nil connectionOptions:(id)nil];
		UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
		window.windowScene = scene;
		[window makeKeyAndVisible];
		UIView *view = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 20, 20)];
		[window addSubview:view];

		[UIView disableAnimation];
		[UIView animateWithDuration:0.3 animations:^{ view.alpha = 0.25; }];
		expect(view.alpha == 0.25 && [view.layer animationForKey:@"opacity"] == nil,
			"disableAnimation suppresses layer animation in animateWithDuration:");
		[UIView enableAnimation];

		[UIView animateWithDuration:0.3 animations:^{ view.alpha = 0.75; }];
		expect(view.alpha == 0.75 && [view.layer animationForKey:@"opacity"] != nil,
			"enableAnimation restores layer animation in animateWithDuration:");
		[view.layer removeAllAnimations];

		Method dm = class_getClassMethod([UIView class], dis);
		Method em = class_getClassMethod([UIView class], ena);
		expect(dm != NULL && em != NULL, "class methods found");
		if (dm != NULL && em != NULL) {
			Method methods[2] = {dm, em};
			const char *names[2] = {"disableAnimation", "enableAnimation"};
			for (int i = 0; i < 2; i++) {
				char retType[16] = {0};
				method_getReturnType(methods[i], retType, sizeof(retType));
				expect(strcmp(retType, @encode(void)) == 0 && method_getNumberOfArguments(methods[i]) == 2,
					names[i]);
#ifdef DARLING
				Dl_info info = {0};
				IMP imp = method_getImplementation(methods[i]);
				expect(imp != NULL && dladdr((const void *)imp, &info) != 0
					&& info.dli_fname != NULL && strstr(info.dli_fname, "UIKitCore.framework/") != NULL,
					names[i]);
#endif
			}
		}
	}
	puts(failures ? "FAIL" : "PASS");
	return failures != 0;
}
