/* Copyright (C) 2026 Lubos Dolezel
 *
 * The factory methods and initializers of UIColor sent to the class of a dynamic color give a plain color with the
 * components asked for. A copy of a dynamic color still follows the traits, no provider gives no color, and a provider that
 * gives none raises NSInternalInconsistencyException. Same results on macOS 26.7.3 (Mac Catalyst). */
#import <UIKit/UIKit.h>
#include <math.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static BOOL is(UIColor *color, CGFloat r, CGFloat g, CGFloat b)
{
	CGFloat c[4] = { -1, -1, -1, -1 };
	return color != nil && [color getRed:&c[0] green:&c[1] blue:&c[2] alpha:&c[3]] && fabs(c[0] - r) < 0.005 && fabs(c[1] - g) < 0.005
	       && fabs(c[2] - b) < 0.005 && c[3] == 1;
}

int main(void)
{
	@autoreleasepool {
		UIColor *dynamic = [UIColor colorWithDynamicProvider:^UIColor *(UITraitCollection *traits) {
			return traits.userInterfaceStyle == UIUserInterfaceStyleDark ? [UIColor blueColor] : [UIColor redColor];
		}];
		Class cls = [dynamic class];
		CHECK(is([cls colorWithRed:0.1 green:0.2 blue:0.3 alpha:1], 0.1, 0.2, 0.3));
		CHECK(is([[cls alloc] initWithRed:0.1 green:0.2 blue:0.3 alpha:1], 0.1, 0.2, 0.3));
		CHECK(is([cls colorWithHue:0.1 saturation:0.2 brightness:0.3 alpha:1], 0.3, 0.276, 0.24));
		CHECK(is([cls colorWithCGColor:[UIColor greenColor].CGColor], 0, 1, 0));

		UITraitCollection *dark = [UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleDark];
		CHECK(is([[dynamic copy] resolvedColorWithTraitCollection:dark], 0, 0, 1));

		UIColor *(^none)(UITraitCollection *) = nil;
		CHECK([UIColor colorWithDynamicProvider:none] == nil);
		NSString *raised = nil;
		@try {
			CGFloat r, g, b, a;
			[[UIColor colorWithDynamicProvider:^UIColor *(UITraitCollection *traits) { return (UIColor *)nil; }] getRed:&r green:&g blue:&b alpha:&a];
		} @catch (NSException *exception) {
			raised = exception.name;
		}
		CHECK([raised isEqualToString:NSInternalInconsistencyException]);
	}
	if (failures == 0)
		printf("OK: colors made by the class of a dynamic color\n");
	return failures != 0;
}
