// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Private -[UIFont _scaledValueForValue:] method:
// selector registration, encoding, IMP image origin, parity with
// UIFontMetrics -scaledValueForValue: across positive, zero, negative, and
// fractional values on system and text-style fonts.

#import <UIKit/UIKit.h>
#ifdef DARLING
#include <dlfcn.h>
#endif
#include <math.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface UIFont (TestScaledValueForValue)
- (CGFloat)_scaledValueForValue:(CGFloat)value;
@end

static int failures = 0;

static void expect(int cond, const char *what)
{
	printf("%s: %s\n", cond ? "ok" : "FAIL", what);
	if (!cond) failures++;
}

int main(void)
{
	@autoreleasepool {
		SEL sel = @selector(_scaledValueForValue:);
		expect([UIFont instancesRespondToSelector:sel], "UIFont responds to _scaledValueForValue:");

		Method m = class_getInstanceMethod([UIFont class], sel);
		expect(m != NULL, "instance method registered");
		if (m) {
			char ret[16] = {0};
			char arg[16] = {0};
			method_getReturnType(m, ret, sizeof(ret));
			method_getArgumentType(m, 2, arg, sizeof(arg));
			expect(strcmp(ret, @encode(CGFloat)) == 0, "returns CGFloat");
			expect(method_getNumberOfArguments(m) == 3, "takes 1 explicit arg");
			expect(strcmp(arg, @encode(CGFloat)) == 0, "arg 0 is CGFloat");

#ifdef DARLING
			Method ref = class_getInstanceMethod([UIFontMetrics class], @selector(scaledValueForValue:));
			Dl_info mInfo = {0}, refInfo = {0};
			expect(ref != NULL
				&& dladdr((const void *)method_getImplementation(m), &mInfo) != 0
				&& dladdr((const void *)method_getImplementation(ref), &refInfo) != 0
				&& mInfo.dli_fbase == refInfo.dli_fbase,
				"_scaledValueForValue: IMP originates in UIKitCore");
#endif
		}

		if ([UIFont instancesRespondToSelector:sel]) {
			UIFont *sys = [UIFont systemFontOfSize:17];
			UIFont *body = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
			UIFont *large = [UIFont preferredFontForTextStyle:UIFontTextStyleLargeTitle];
			expect(sys != nil && body != nil && large != nil, "fonts created");

			static const CGFloat inputs[] = { 0.0, 1.0, 12.5, 44.0, -8.25 };
			for (size_t i = 0; i < sizeof(inputs) / sizeof(inputs[0]); i++) {
				CGFloat v = inputs[i];
				CGFloat sv = [sys _scaledValueForValue:v];
				CGFloat bv = [body _scaledValueForValue:v];
				CGFloat lv = [large _scaledValueForValue:v];
				expect(isfinite(sv) && isfinite(bv) && isfinite(lv), "scaled values are finite");
#ifdef DARLING
				// Unmeasured on macOS: Darling UIFontMetrics currently scales 1x.
				CGFloat want = [[UIFontMetrics defaultMetrics] scaledValueForValue:v];
				expect(fabs(sv - want) < 1e-6, "systemFont matches defaultMetrics");
				expect(fabs(bv - want) < 1e-6, "body textStyle matches defaultMetrics");
				expect(fabs(lv - want) < 1e-6, "largeTitle textStyle matches defaultMetrics");
#endif
			}
		}

		printf("%s\n", failures == 0 ? "PASS" : "FAILED");
		fflush(stdout);
		return failures == 0 ? 0 : 1;
	}
}
