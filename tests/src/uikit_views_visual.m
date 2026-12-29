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
/* Traits, images, colors, button configurations, unavailable content and the
 * focus and animation properties: state that needs no window server. */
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
		UITraitCollection *traits = [UITraitCollection traitCollectionWithTraits:^(id<UIMutableTraits> mutableTraits) {
			[mutableTraits setLegibilityWeight:UILegibilityWeightBold];
		}];
		expect([traits legibilityWeight] == UILegibilityWeightBold, "trait built with a mutation block");

		UIButtonConfiguration *filled = [UIButtonConfiguration filledButtonConfiguration];
		[filled setTitle:@"Go"];
		UIButton *button = [UIButton buttonWithConfiguration:filled primaryAction:nil];
		expect([[[button configuration] title] isEqualToString:@"Go"], "configuration is kept");
		expect([[[button titleLabel] text] isEqualToString:@"Go"], "configuration title is shown");
		expect([button intrinsicContentSize].height > 0, "configured button has a size");
		__block int updates = 0;
		[button setConfigurationUpdateHandler:^(UIButton *updated) { updates++; }];
		[button updateConfiguration];
		expect(updates == 1, "the update handler runs");

		UIContentUnavailableConfiguration *search = [UIContentUnavailableConfiguration searchConfiguration];
		UIContentUnavailableView *empty = [[UIContentUnavailableView alloc] initWithConfiguration:search];
		[empty setFrame:CGRectMake(0, 0, 300, 400)];
		[empty layoutIfNeeded];
		expect([[empty subviews] count] >= 2, "the search state has an image and text");

		expect(UIContentSizeCategoryIsAccessibilityCategory(UIContentSizeCategoryAccessibilityMedium), "accessibility size");
		expect(UIContentSizeCategoryCompareToCategory(UIContentSizeCategorySmall, UIContentSizeCategoryLarge)
		       == NSOrderedAscending, "size categories are ordered");

		CGFloat hue, saturation, brightness, alpha;
		expect([[UIColor redColor] getHue:&hue saturation:&saturation brightness:&brightness alpha:&alpha]
		       && saturation == 1 && brightness == 1, "hue of red");

		UIImageView *images = [[UIImageView alloc] initWithFrame:CGRectMake(0, 0, 10, 10)];
		UIImage *frame = [[[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(10, 10)]
			imageWithActions:^(UIGraphicsImageRendererContext *context) {
				[context fillRect:CGRectMake(0, 0, 10, 10)];
			}];
		[images setAnimationImages:@[frame, frame]];
		[images startAnimating];
		expect([images isAnimating], "animating");
		[images stopAnimating];
		expect(![images isAnimating], "stopped");

		UIView *view = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 20, 20)];
		[view setSemanticContentAttribute:UISemanticContentAttributeForceRightToLeft];
		expect([view effectiveUserInterfaceLayoutDirection] == UIUserInterfaceLayoutDirectionRightToLeft,
		       "forced right to left");
		[view setFocusGroupIdentifier:@"group"];
		expect([[view focusGroupIdentifier] isEqualToString:@"group"], "focus group identifier");
	}
	if (failures == 0)
		puts("uikit_views_visual: OK");
	return failures != 0;
}
