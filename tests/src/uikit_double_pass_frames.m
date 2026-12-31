// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Lubos Dolezel
//
// A view that asks for two constraint passes learns the solver's width in between, while every frame is still the old one.
// Frames are set once, after the second pass, and a pass that finds the same result moves nothing: a view that is moved
// for a moment asks for layout again, and the display then never comes to rest.
// Checked on macOS 26.7.3 (Mac Catalyst, black-box).

#import <UIKit/UIKit.h>
#include <math.h>
#include <stdio.h>

static int failures, moved, asked, layouts;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

@interface UIView (DoublePass)
- (BOOL)_needsDoubleUpdateConstraintsPass;
@end

// 500 points of text in lines of 20
@interface Wrapping : UIView {
@public
	CGFloat width;
	CGRect engineBounds, frameThen;
}
@end

@implementation Wrapping
- (BOOL)_needsDoubleUpdateConstraintsPass { return YES; }
- (void)_prepareForFirstIntrinsicContentSizeCalculation
{
	width = 0;
	[self invalidateIntrinsicContentSize];
}
- (void)_prepareForSecondIntrinsicContentSizeCalculationWithLayoutEngineBounds:(CGRect)bounds
{
	asked++;
	width = bounds.size.width;
	engineBounds = bounds;
	frameThen = [self frame];
	[self invalidateIntrinsicContentSize];
}
- (CGSize)intrinsicContentSize
{
	return width > 0 && width < 500 ? CGSizeMake(width, 20 * ceil(500 / width)) : CGSizeMake(500, 20);
}
@end

// counts the positions it is put at; one frame may be set as a whole or as a center and a size
@interface Below : UIView {
	CGFloat last;
}
@end
@implementation Below
- (void)putAt:(CGFloat)top
{
	if (top != last)
		moved++;
	last = top;
}
- (void)setCenter:(CGPoint)center
{
	[super setCenter:center];
	[self putAt:CGRectGetMinY([self frame])];
}
- (void)setFrame:(CGRect)frame
{
	[super setFrame:frame];
	[self putAt:CGRectGetMinY(frame)];
}
@end

@interface Root : UIView
@end
@implementation Root
- (void)layoutSubviews
{
	layouts++;
	[super layoutSubviews];
}
@end

int main(void)
{
	@autoreleasepool {
		Root *root = [[Root alloc] initWithFrame:CGRectMake(0, 0, 200, 400)];
		Wrapping *text = [[Wrapping alloc] init];
		Below *below = [[Below alloc] init];
		for (UIView *view in @[text, below]) {
			[view setTranslatesAutoresizingMaskIntoConstraints:NO];
			[root addSubview:view];
		}
		[NSLayoutConstraint activateConstraints:@[
			[[text topAnchor] constraintEqualToAnchor:[root topAnchor]],
			[[text leadingAnchor] constraintEqualToAnchor:[root leadingAnchor]],
			[[text trailingAnchor] constraintEqualToAnchor:[root trailingAnchor]],
			[[below topAnchor] constraintEqualToAnchor:[text bottomAnchor]],
			[[below leadingAnchor] constraintEqualToAnchor:[root leadingAnchor]],
			[[below widthAnchor] constraintEqualToConstant:50],
			[[below heightAnchor] constraintEqualToConstant:10],
		]];
		moved = 0;
		[root layoutIfNeeded];
		CHECK(CGRectEqualToRect([text frame], CGRectMake(0, 0, 200, 60)));
		CHECK(CGRectEqualToRect([below frame], CGRectMake(0, 60, 50, 10)));
		CHECK(CGRectEqualToRect(text->engineBounds, CGRectMake(0, 0, 200, 20)));
		CHECK(CGRectIsEmpty(text->frameThen));
		CHECK(moved == 1);

		// the same result again
		moved = asked = 0;
		[root setNeedsLayout];
		[text invalidateIntrinsicContentSize];
		[root layoutIfNeeded];
		CHECK(asked > 0 && moved == 0);
		CHECK(CGRectEqualToRect(text->frameThen, CGRectMake(0, 0, 200, 60)));

		// nothing asks for another pass
		layouts = asked = 0;
		[root layoutIfNeeded];
		[root layoutIfNeeded];
		CHECK(layouts == 0 && asked == 0 && moved == 0);

		[root setFrame:CGRectMake(0, 0, 100, 400)];
		[root layoutIfNeeded];
		CHECK(CGRectEqualToRect(text->engineBounds, CGRectMake(0, 0, 100, 20)));
		CHECK(CGRectEqualToRect(text->frameThen, CGRectMake(0, 0, 200, 60)));
		CHECK(CGRectEqualToRect([text frame], CGRectMake(0, 0, 100, 100)));
		CHECK(CGRectEqualToRect([below frame], CGRectMake(0, 100, 50, 10)) && moved == 1);
	}
	if (!failures)
		printf("PASS\n");
	return failures;
}
