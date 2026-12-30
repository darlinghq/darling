// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// UIKit: private +[UIColor systemBlackColor]. No window is needed.
// Not yet directly measured on macOS 26; verifies opaque black in light and dark styles.
#import <UIKit/UIKit.h>
#include <math.h>
#include <stdio.h>

@interface UIColor (PrivateSystemBlack)
+ (UIColor *)systemBlackColor;
@end

static int failures;

static void expect(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		failures++;
}

static BOOL isBlackWithAlpha(UIColor *color, CGFloat expectedAlpha)
{
	CGFloat r = -1, g = -1, b = -1, a = -1;
	if (![color getRed:&r green:&g blue:&b alpha:&a])
		return NO;
	return fabs(r) < 1e-6 && fabs(g) < 1e-6 && fabs(b) < 1e-6 && fabs(a - expectedAlpha) < 1e-6;
}

int main(void)
{
	@autoreleasepool {
		expect([UIColor respondsToSelector:@selector(systemBlackColor)], "UIColor respondsToSelector:systemBlackColor");
		if (![UIColor respondsToSelector:@selector(systemBlackColor)]) {
			puts("FAIL");
			return 1;
		}
		UIColor *black = [UIColor systemBlackColor];
		expect([black isKindOfClass:[UIColor class]], "systemBlackColor returns UIColor");
		expect([UIColor systemBlackColor] == black, "systemBlackColor is a stable singleton");
		expect([black CGColor] != NULL, "systemBlackColor has CGColor");

		UITraitCollection *light = [UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleLight];
		UITraitCollection *dark = [UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleDark];
		expect(isBlackWithAlpha([black resolvedColorWithTraitCollection:light], 1.0), "light style resolves to opaque black");
		expect(isBlackWithAlpha([black resolvedColorWithTraitCollection:dark], 1.0), "dark style resolves to opaque black");
		expect(isBlackWithAlpha([[black colorWithAlphaComponent:0.5] resolvedColorWithTraitCollection:light], 0.5),
			"colorWithAlphaComponent: preserves black in light style");
		expect(isBlackWithAlpha([[black colorWithAlphaComponent:0.5] resolvedColorWithTraitCollection:dark], 0.5),
			"colorWithAlphaComponent: preserves black in dark style");

		NSError *error = nil;
		NSData *data = [NSKeyedArchiver archivedDataWithRootObject:black requiringSecureCoding:YES error:&error];
		expect(data != nil && error == nil, "secure coding archive succeeds");
		error = nil;
		UIColor *decoded = data ? [NSKeyedUnarchiver unarchivedObjectOfClass:[UIColor class] fromData:data error:&error] : nil;
		expect(decoded != nil && error == nil && [decoded isEqual:black], "secure coding round-trip equals systemBlackColor");
		expect(isBlackWithAlpha([decoded resolvedColorWithTraitCollection:light], 1.0)
			&& isBlackWithAlpha([decoded resolvedColorWithTraitCollection:dark], 1.0),
			"decoded color resolves to opaque black in light and dark styles");
	}
	puts(failures ? "FAIL" : "PASS");
	return failures != 0;
}
