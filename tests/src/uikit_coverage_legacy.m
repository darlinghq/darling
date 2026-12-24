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
/* Older API: actions of a segmented control, slider ticks, custom spacing. */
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
		UIAction *action = [UIAction actionWithTitle:@"one" image:nil identifier:@"first" handler:^(UIAction *a) {}];
		UISegmentedControl *control = [[UISegmentedControl alloc] initWithFrame:CGRectZero actions:@[action]];
		[control insertSegmentWithTitle:@"zero" atIndex:0 animated:NO];
		expect([control actionForSegmentAtIndex:1] == action, "the action follows its segment");
		expect([control segmentIndexForActionIdentifier:@"first"] == 1, "index by identifier");
		expect([control segmentIndexForActionIdentifier:@"none"] == NSNotFound, "unknown identifier");

		UISliderTrackConfiguration *track = [UISliderTrackConfiguration configurationWithNumberOfTicks:3];
		expect(track.ticks.count == 3 && track.ticks[1].position == 0.5f, "even ticks");

		UIStackView *stack = [[UIStackView alloc] initWithFrame:CGRectZero];
		UIView *view = [[UIView alloc] initWithFrame:CGRectZero];
		expect([stack customSpacingAfterView:view] == UIStackViewSpacingUseDefault, "default spacing");
		[stack setCustomSpacing:3 afterView:view];
		expect([stack customSpacingAfterView:view] == 3, "custom spacing");
	}
	if (!failures)
		puts("PASS UIKit legacy additions");
	return failures != 0;
}
