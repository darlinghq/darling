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

/* The system spacing between baselines (a quirk) and the spacings of a stack view,
 * as measured on macOS 26.7.3 (Mac Catalyst).  Passes there too. */
#import <UIKit/UIKit.h>

static int failures;

#define CHECK(ok, ...) do { BOOL good_ = (ok); printf("%s ", good_ ? "ok  " : "FAIL"); printf(__VA_ARGS__); printf("\n"); failures += !good_; } while (0)

static UILabel *label(CGFloat size)
{
	UILabel *label = [[UILabel alloc] init];
	label.text = @"Hxg";
	label.font = [UIFont systemFontOfSize:size];
	label.translatesAutoresizingMaskIntoConstraints = NO;
	return label;
}

static UIView *plain(void)
{
	UIView *view = [[UIView alloc] init];
	view.translatesAutoresizingMaskIntoConstraints = NO;
	[view.heightAnchor constraintEqualToConstant:20].active = YES;
	[view.widthAnchor constraintEqualToConstant:20].active = YES;
	return view;
}

static CGFloat between(NSLayoutYAxisAnchor *above, NSLayoutYAxisAnchor *below, CGFloat multiplier)
{
	return [below constraintEqualToSystemSpacingBelowAnchor:above multiplier:multiplier].constant;
}

/* The distance between the tops of two views in a stack. */
static CGFloat stacked(UIView *above, UIView *below, CGFloat spacing, CGFloat custom, BOOL baselines)
{
	UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 300, 300)];
	UIStackView *stack = [[UIStackView alloc] initWithArrangedSubviews:@[above, below]];
	stack.axis = UILayoutConstraintAxisVertical;
	stack.spacing = spacing;
	stack.baselineRelativeArrangement = baselines;
	stack.translatesAutoresizingMaskIntoConstraints = NO;
	if (custom != UIStackViewSpacingUseDefault)
		[stack setCustomSpacing:custom afterView:above];
	[root addSubview:stack];
	[stack.leadingAnchor constraintEqualToAnchor:root.leadingAnchor].active = YES;
	[stack.topAnchor constraintEqualToAnchor:root.topAnchor].active = YES;
	[root layoutIfNeeded];
	[root.layer layoutIfNeeded];
	return below.frame.origin.y - above.frame.origin.y;
}

int main(void)
{
	@autoreleasepool {
		static const CGFloat sizes[] = {9, 13, 17, 28, 40};
		for (int i = 0; i < 5; i++)
			for (int j = 0; j < 5; j++) {
				UILabel *a = label(sizes[i]), *b = label(sizes[j]);
				CGFloat exact = -a.font.descender + b.font.lineHeight + b.font.descender;
				CGFloat one = between(a.lastBaselineAnchor, b.firstBaselineAnchor, 1);
				CGFloat ten = between(a.lastBaselineAnchor, b.firstBaselineAnchor, 10);
				CHECK(one == ceil(exact - 0.001) && ten == ceil(10 * exact - 0.001),
				      "%g over %g points: %g, ten times %g (exact %g)", sizes[i], sizes[j], one, ten, exact);
			}
		UILabel *a = label(17), *b = label(17);
		UIView *view = plain();
		CGFloat line = a.font.lineHeight;
		CHECK(between(a.bottomAnchor, b.topAnchor, 1) == 8 && between(a.bottomAnchor, b.topAnchor, 2) == 16, "between edges");
		CHECK(between(a.lastBaselineAnchor, b.topAnchor, 1) == between(a.lastBaselineAnchor, b.firstBaselineAnchor, 1),
		      "a baseline at one end is enough");
		CGFloat under = between(a.lastBaselineAnchor, view.topAnchor, 10);
		CHECK(under >= 5 * line && under <= 5 * line + 1, "a view under text: %g for a line of %g", under, line);
		CGFloat over = between(view.bottomAnchor, a.firstBaselineAnchor, 10);
		CHECK(over == ceil(11 * line - 0.001), "text under a view: %g for a line of %g", over, line);
		CHECK(between(view.lastBaselineAnchor, plain().firstBaselineAnchor, 1) == 8, "no text at all");

		CGFloat height = label(17).intrinsicContentSize.height;
		CHECK(stacked(label(17), label(13), 4, UIStackViewSpacingUseDefault, NO) == height + 4, "a stack's spacing");
		CHECK(stacked(label(17), label(13), UIStackViewSpacingUseSystem, UIStackViewSpacingUseDefault, NO) == height + 8, "the system's");
		CHECK(stacked(label(17), label(13), UIStackViewSpacingUseDefault, UIStackViewSpacingUseDefault, NO) == height, "the default");
		CHECK(stacked(label(17), label(13), 4, 30, NO) == height + 30, "a custom one");
		CHECK(stacked(label(17), label(13), 4, UIStackViewSpacingUseSystem, NO) == height + 8, "the system's as a custom one");
		CGFloat none = stacked(label(17), label(13), 0, UIStackViewSpacingUseDefault, YES);
		CGFloat system = stacked(label(17), label(13), UIStackViewSpacingUseSystem, UIStackViewSpacingUseDefault, YES);
		CGFloat expected = between(label(17).lastBaselineAnchor, label(13).firstBaselineAnchor, 1);
		CHECK(none < height / 2, "baseline on baseline: %g", none);
		CHECK(fabs(system - none - expected) <= 1, "the system's between baselines: %g and %g more", system, expected);
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
