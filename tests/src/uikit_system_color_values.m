// The light and dark values of the system colors that differ between Mac Catalyst and iOS: a Mac Catalyst program gets
// those that such a program got on macOS 27.3.
// Copyright (C) 2026 Lubos Dolezel
#import <UIKit/UIKit.h>
#include <math.h>
#include <stdio.h>

static int failures;

static void check(UIColor *color, const char *name, const int values[2][4])
{
	for (int dark = 0; dark < 2; dark++) {
		UITraitCollection *traits = [UITraitCollection traitCollectionWithUserInterfaceStyle:
			dark ? UIUserInterfaceStyleDark : UIUserInterfaceStyleLight];
		CGFloat c[4] = { -1, -1, -1, -1 };
		[[color resolvedColorWithTraitCollection:traits] getRed:&c[0] green:&c[1] blue:&c[2] alpha:&c[3]];
		for (int i = 0; i < 4; i++)
			if (lround(c[i] * 255) != values[dark][i]) {
				failures++;
				printf("FAIL: %s, %s, component %d is %ld, expected %d\n", name, dark ? "dark" : "light", i,
				       lround(c[i] * 255), values[dark][i]);
			}
	}
}

#define COLOR(name, ...) { static const int values[2][4] = { __VA_ARGS__ }; check([UIColor name], #name, values); }

int main(void)
{
	@autoreleasepool {
		COLOR(systemGrayColor, { 142, 142, 147, 255 }, { 152, 152, 157, 255 })
		COLOR(labelColor, { 0, 0, 0, 216 }, { 255, 255, 255, 216 })
		COLOR(secondaryLabelColor, { 0, 0, 0, 127 }, { 255, 255, 255, 140 })
		COLOR(tertiaryLabelColor, { 0, 0, 0, 66 }, { 255, 255, 255, 63 })
		COLOR(quaternaryLabelColor, { 0, 0, 0, 25 }, { 255, 255, 255, 25 })
		COLOR(placeholderTextColor, { 0, 0, 0, 66 }, { 255, 255, 255, 63 })
		COLOR(separatorColor, { 0, 0, 0, 26 }, { 255, 255, 255, 31 })
		COLOR(opaqueSeparatorColor, { 231, 231, 232, 255 }, { 42, 42, 44, 255 })
		COLOR(systemBackgroundColor, { 255, 255, 255, 255 }, { 30, 30, 30, 255 })
		COLOR(secondarySystemBackgroundColor, { 236, 236, 236, 255 }, { 50, 50, 50, 255 })
		COLOR(tertiarySystemBackgroundColor, { 213, 213, 213, 255 }, { 70, 70, 70, 255 })
		COLOR(systemGroupedBackgroundColor, { 236, 236, 236, 255 }, { 30, 30, 30, 255 })
		COLOR(secondarySystemGroupedBackgroundColor, { 255, 255, 255, 255 }, { 50, 50, 50, 255 })
		COLOR(tertiarySystemGroupedBackgroundColor, { 213, 213, 213, 255 }, { 70, 70, 70, 255 })
	}
	if (failures == 0)
		puts("PASS");
	return failures != 0;
}
