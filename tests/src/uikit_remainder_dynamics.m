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

// Float ranges, the attachment constructors and the accessibility block
// properties (public UIKit API).  Exit status: the number of failed checks.
#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
	if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
}

int main(void)
{
	@autoreleasepool {
		expect(UIFloatRangeIsInfinite(UIFloatRangeInfinite), "infinite range");
		expect(!UIFloatRangeIsInfinite(UIFloatRangeZero), "zero range is finite");
		expect(UIFloatRangeIsEqualToRange(UIFloatRangeMake(-1, 2), UIFloatRangeMake(-1, 2)), "equal ranges");

		UIView *a = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 10, 10)];
		UIView *b = [[UIView alloc] initWithFrame:CGRectMake(30, 0, 10, 10)];
		UIAttachmentBehavior *pin = [UIAttachmentBehavior pinAttachmentWithItem:a attachedToItem:b
		                                                       attachmentAnchor:CGPointMake(20, 5)];
		expect(pin.items.count == 2 && pin.length == 0, "pin attachment");
		expect(UIFloatRangeIsInfinite(pin.attachmentRange), "default range");
		UIAttachmentBehavior *slider = [UIAttachmentBehavior slidingAttachmentWithItem:a attachmentAnchor:a.center
		                                                             axisOfTranslation:(CGVector){1, 0}];
		slider.attachmentRange = UIFloatRangeMake(-5, 5);
		expect(slider.items.count == 1 && slider.attachmentRange.maximum == 5, "sliding attachment");

		NSObject *object = [[NSObject alloc] init];
		object.accessibilityHeaderElementsBlock = ^NSArray *{ return @[@1]; };
		expect([object.accessibilityHeaderElementsBlock() count] == 1, "header elements block");
		expect(object.accessibilityTextInputResponderBlock == nil, "no text input block by default");
	}
	if (!failures)
		printf("PASS\n");
	return failures;
}
