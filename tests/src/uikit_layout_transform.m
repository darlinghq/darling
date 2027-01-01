// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Lubos Dolezel
//
// Layout does not see a view's transform: a constrained view gets its size and center, also with another anchor point, and
// a view placed by its frame counts without its transform. Laying out again changes nothing.
// Checked on macOS 26.7.3 (Mac Catalyst, black-box).

#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>
#include <math.h>
#include <stdio.h>

static int failures;

static void check(int line, UIView *view, CGFloat width, CGFloat height, CGFloat x, CGFloat y)
{
	CGSize size = [view bounds].size;
	CGPoint center = [view center];
	if (fabs(size.width - width) > 1e-6 || fabs(size.height - height) > 1e-6 || fabs(center.x - x) > 1e-6
	    || fabs(center.y - y) > 1e-6) {
		printf("FAIL line %d: %gx%g at %g,%g, expected %gx%g at %g,%g\n", line, size.width, size.height, center.x, center.y,
		       width, height, x, y);
		failures++;
	}
}
#define CHECK(...) check(__LINE__, __VA_ARGS__)

static void run(CGAffineTransform transform, CGPoint anchor, BOOL afterPass)
{
	UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 400, 400)];
	UIView *fixed = [[UIView alloc] init], *below = [[UIView alloc] init], *next = [[UIView alloc] init];
	UIView *framed = [[UIView alloc] initWithFrame:CGRectMake(100, 100, 40, 40)];
	for (UIView *view in @[fixed, below, next, framed])
		[root addSubview:view];
	for (UIView *view in @[fixed, below, next])
		[view setTranslatesAutoresizingMaskIntoConstraints:NO];
	NSMutableArray *constraints = [NSMutableArray arrayWithArray:@[
		[[fixed topAnchor] constraintEqualToAnchor:[root topAnchor] constant:10],
		[[fixed leadingAnchor] constraintEqualToAnchor:[root leadingAnchor] constant:20],
		[[fixed widthAnchor] constraintEqualToConstant:60],
		[[fixed heightAnchor] constraintEqualToConstant:40],
		[[below topAnchor] constraintEqualToAnchor:[fixed bottomAnchor]],
		[[below leadingAnchor] constraintEqualToAnchor:[fixed trailingAnchor]],
		[[next topAnchor] constraintEqualToAnchor:[framed bottomAnchor]],
		[[next leadingAnchor] constraintEqualToAnchor:[framed trailingAnchor]],
	]];
	for (UIView *view in @[below, next]) {
		[constraints addObject:[[view widthAnchor] constraintEqualToConstant:10]];
		[constraints addObject:[[view heightAnchor] constraintEqualToConstant:10]];
	}
	[NSLayoutConstraint activateConstraints:constraints];
	if (afterPass)
		[root layoutIfNeeded];
	for (UIView *view in @[fixed, framed]) {
		[[view layer] setAnchorPoint:anchor];
		[view setTransform:transform];
	}
	CGFloat edge = 120 + (1 - anchor.x) * 40 + 5; // the frame moves with the anchor point, its center does not
	for (int pass = 0; pass < 3; pass++) {
		[[below widthAnchor] constraintGreaterThanOrEqualToConstant:pass].active = YES;
		[root setNeedsLayout];
		[root layoutIfNeeded];
		CHECK(fixed, 60, 40, 50, 30);
		CHECK(below, 10, 10, 85, 55);
		CHECK(framed, 40, 40, 120, 120);
		CHECK(next, 10, 10, edge, edge);
	}
	[fixed setTransform:CGAffineTransformIdentity];
	[root layoutIfNeeded];
	CHECK(fixed, 60, 40, 50, 30);
}

int main(void)
{
	@autoreleasepool {
		CGPoint middle = CGPointMake(0.5, 0.5);
		CGAffineTransform half = CGAffineTransformMakeScale(0.5, 0.5);
		run(CGAffineTransformIdentity, middle, NO);
		run(half, middle, NO);
		run(half, middle, YES);
		run(CGAffineTransformMakeRotation(M_PI_2), middle, NO);
		run(CGAffineTransformIdentity, CGPointZero, NO);
		run(half, CGPointZero, NO);
	}
	if (!failures)
		printf("PASS\n");
	return failures;
}
