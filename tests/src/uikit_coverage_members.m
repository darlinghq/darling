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
/* Members added to existing classes, as far as they need no window server. */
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

@interface Target : NSObject
- (void)go:(id)sender;
@end
@implementation Target
- (void)go:(id)sender {}
@end

static UIImage *pixel(void)
{
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, 1, 1, 8, 4, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	CGImageRef bitmap = CGBitmapContextCreateImage(context);
	UIImage *image = [UIImage imageWithCGImage:bitmap];
	CGImageRelease(bitmap);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	return image;
}

int main(void)
{
	@autoreleasepool {
		UIControl *control = [[UIControl alloc] initWithFrame:CGRectZero];
		Target *target = [[Target alloc] init];
		[control addTarget:target action:@selector(go:) forControlEvents:UIControlEventTouchUpInside];
		expect([[control actionsForTarget:target forControlEvent:UIControlEventTouchUpInside] isEqual:@[@"go:"]], "registered action");
		expect([control actionsForTarget:target forControlEvent:UIControlEventValueChanged] == nil, "no action for another event");
		control.contentHorizontalAlignment = UIControlContentHorizontalAlignmentTrailing;
		expect(control.effectiveContentHorizontalAlignment == UIControlContentHorizontalAlignmentRight, "trailing is right");
		control.toolTip = @"tip";
		expect([control.toolTip isEqualToString:@"tip"] && control.toolTipInteraction != nil, "tool tip");
		control.toolTip = nil;
		expect(control.toolTipInteraction == nil, "tool tip removed");

		UISlider *slider = [[UISlider alloc] initWithFrame:CGRectZero];
		UIImage *image = pixel();
		[slider setMinimumTrackImage:image forState:UIControlStateNormal];
		expect([slider minimumTrackImageForState:UIControlStateHighlighted] == image, "normal image is the fallback");

		UIScrollView *scroll = [[UIScrollView alloc] initWithFrame:CGRectZero];
		expect(scroll.bouncesVertically && scroll.panGestureRecognizer == scroll.panGestureRecognizer, "scroll view defaults");

		UIImageView *view = [[UIImageView alloc] initWithFrame:CGRectZero];
		view.animationImages = @[image, pixel()];
		[view startAnimating];
		expect(view.animating && view.image == image, "animation shows the first frame");
		[view stopAnimating];
		expect(!view.animating && view.image == nil, "animation restores the image");
	}
	if (!failures)
		puts("PASS UIKit member additions");
	return failures != 0;
}
