/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/
/* Constants, string conversions and NSValue geometry.  Expected values were
 * observed from a Mac Catalyst program on macOS 27.3. */
#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures;

static void expect(BOOL ok, const char *what)
{
	if (!ok) {
		fprintf(stderr, "FAIL: %s\n", what);
		failures++;
	}
}

int main(void)
{
	@autoreleasepool {
		expect([UIMenuNewItem isEqualToString:@"com.apple.menu.new-item"], "UIMenuNewItem");
		expect([UIActionPaste isEqualToString:@"com.apple.action.paste"], "UIActionPaste");
		expect(UIKeyboardHIDUsageKeyboardB == 0x05 && UIKeyboardHIDUsageKeyboardLeftShift == 0xE1, "HID usages");
		expect(UIFontWidthStandard == 0 && UIFontWidthExpanded > 0, "font widths");
		expect(UIPointerAccessoryPositionRight.offset == 14, "pointer accessory position");

		expect([NSStringFromCGVector((CGVector){1.5, -2}) isEqualToString:@"{1.5, -2}"], "vector string");
		expect([NSStringFromUIEdgeInsets(UIEdgeInsetsMake(1, 2.5, 3, -4)) isEqualToString:@"{1, 2.5, 3, -4}"], "insets string");
		expect([NSStringFromUIOffset(UIOffsetMake(1, 0.1)) isEqualToString:@"{1, 0.10000000000000001}"], "offset string");
		expect(UIEdgeInsetsEqualToEdgeInsets(UIEdgeInsetsFromString(@"{1, 2, 3, 4}"), UIEdgeInsetsMake(1, 2, 3, 4)), "insets parse");
		expect(UIEdgeInsetsEqualToEdgeInsets(UIEdgeInsetsFromString(@"{1,2}"), UIEdgeInsetsZero), "short insets parse as zero");
		expect(CGAffineTransformIsIdentity(CGAffineTransformFromString(@"bogus")), "bad transform parses as identity");
		CGAffineTransform t = CGAffineTransformFromString(@"[1, 2, 3, 4, 5, 6]");
		expect(t.a == 1 && t.ty == 6, "transform parse");

		NSDirectionalEdgeInsets d = NSDirectionalEdgeInsetsMake(1, 2, 3, 4);
		expect(NSDirectionalEdgeInsetsEqualToDirectionalEdgeInsets([NSValue valueWithDirectionalEdgeInsets:d].directionalEdgeInsetsValue, d), "NSValue directional insets");
		expect([NSValue valueWithCGRect:CGRectMake(1, 2, 3, 4)].CGRectValue.size.height == 4, "NSValue rect");
		expect([NSValue valueWithCGVector:(CGVector){1, 2}].CGVectorValue.dy == 2, "NSValue vector");

		expect(UIDeviceOrientationIsFlat(UIDeviceOrientationFaceUp), "face up is flat");
		expect(UIDeviceOrientationIsValidInterfaceOrientation(UIDeviceOrientationPortraitUpsideDown), "upside down is valid");
		expect(!UIDeviceOrientationIsValidInterfaceOrientation(UIDeviceOrientationUnknown), "unknown is not valid");
		expect(UIEventButtonMaskForButtonNumber(3) == 4, "button mask");

		CGFloat r, g, b, a;
		UIColor *gray = UIConfigurationColorTransformerGrayscale([UIColor colorWithRed:1 green:0 blue:0 alpha:0.5]);
		expect([gray getRed:&r green:&g blue:&b alpha:&a] && r == g && g == b && a == 0.5, "grayscale transformer");
	}
	if (!failures)
		puts("PASS UIKit constants, geometry strings and NSValue geometry");
	return failures != 0;
}
