// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Lubos Dolezel
//
// -invalidateIntrinsicContentSize has the size asked again in the next pass, and lays out no view whose frame stays as it
// is: neither the view nor the ones around it. A new size is applied. Checked on macOS 26.7.3 (Mac Catalyst, black-box).

#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures;
#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			printf("FAIL line %d: %s\n", __LINE__, #condition); \
			failures++; \
		} \
	} while (0)

@interface Sized : UIView {
@public
	int passes, asked;
	CGFloat width;
}
@end
@implementation Sized
- (void)layoutSubviews
{
	[super layoutSubviews];
	passes++;
}
- (CGSize)intrinsicContentSize
{
	asked++;
	return width > 0 ? CGSizeMake(width, 10) : [super intrinsicContentSize];
}
@end

static void pin(UIView *view, UIView *superview, BOOL fill)
{
	[view setTranslatesAutoresizingMaskIntoConstraints:NO];
	[superview addSubview:view];
	[[view topAnchor] constraintEqualToAnchor:[superview topAnchor]].active = YES;
	[[view leadingAnchor] constraintEqualToAnchor:[superview leadingAnchor]].active = YES;
	if (fill) {
		[[view bottomAnchor] constraintEqualToAnchor:[superview bottomAnchor]].active = YES;
		[[view trailingAnchor] constraintEqualToAnchor:[superview trailingAnchor]].active = YES;
	}
}

int main(void)
{
	@autoreleasepool {
		UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 200, 200)];
		Sized *outer = [[Sized alloc] init], *inner = [[Sized alloc] init];
		inner->width = 30;
		pin(outer, root, YES);
		pin(inner, outer, NO);
		for (int i = 0; i < 4; i++)
			[root layoutIfNeeded];
		CHECK([inner bounds].size.width == 30);

		outer->passes = inner->passes = inner->asked = 0;
		[inner invalidateIntrinsicContentSize];
		CHECK(![[outer layer] needsLayout]);
		CHECK(![[inner layer] needsLayout]);
		for (int i = 0; i < 3; i++)
			[root layoutIfNeeded];
		CHECK(outer->passes == 0);
		CHECK(inner->passes == 0);
		CHECK(inner->asked >= 1);

		inner->width = 40;
		[inner invalidateIntrinsicContentSize];
		[root setNeedsLayout];
		[root layoutIfNeeded];
		CHECK([inner bounds].size.width == 40);
	}
	if (!failures)
		printf("PASS\n");
	return failures;
}
