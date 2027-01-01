/* Copyright (C) 2026 Lubos Dolezel
 *
 * An application's own views in a navigation bar stand in the bar's row: one that places itself by the views around it finds
 * the row, not what the bar is in, and one that wants all the room there is ends before the next items. */
#import <UIKit/UIKit.h>
#include <math.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

@interface SizedView : UIView
@property (nonatomic) CGSize natural;
@property (nonatomic) BOOL centers; /* on the middle of the view its superview is in */
@end

@implementation SizedView

- (CGSize)intrinsicContentSize { return _natural; }

- (void)didMoveToSuperview
{
	[super didMoveToSuperview];
	if (_centers && [self superview] != nil)
		[[[self heightAnchor] constraintEqualToAnchor:[[self superview] heightAnchor]] setActive:YES];
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	UIView *around = [[self superview] superview];
	if (!_centers || around == nil)
		return;
	[self setTransform:CGAffineTransformIdentity];
	CGFloat middle = [self convertPoint:CGPointMake(0, CGRectGetMidY([self bounds])) toView:around].y;
	[self setTransform:CGAffineTransformMakeTranslation(0, CGRectGetMidY([around bounds]) - middle)];
}

@end

static SizedView *sized(CGFloat width, CGFloat height)
{
	SizedView *view = [[SizedView alloc] initWithFrame:CGRectZero];
	view.natural = CGSizeMake(width, height);
	view.translatesAutoresizingMaskIntoConstraints = NO;
	return view;
}

static CGRect inBar(UIView *view, UIView *bar) { return [bar convertRect:view.bounds fromView:view]; }

static void layOut(UIView *view)
{
	for (int i = 0; i < 3; i++) {
		[view setNeedsLayout];
		[view layoutIfNeeded];
	}
}

int main(void)
{
	@autoreleasepool {
		UIView *page = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 600, 779)];
		UINavigationBar *bar = [[UINavigationBar alloc] initWithFrame:CGRectMake(0, 0, 600, 44)];
		[page addSubview:bar];

		SizedView *button = sized(36, 30), *second = sized(28, 30), *greedy = sized(CGFLOAT_MAX, 44);
		button.centers = second.centers = YES;
		UINavigationItem *item = [[UINavigationItem alloc] initWithTitle:@""];
		item.rightBarButtonItems = @[[[UIBarButtonItem alloc] initWithCustomView:button], [[UIBarButtonItem alloc] initWithCustomView:second]];
		item.leftBarButtonItem = [[UIBarButtonItem alloc] initWithCustomView:greedy];
		bar.items = @[item];
		layOut(page);

		CHECK(fabs(CGRectGetMidY(inBar(button, bar)) - 22) < 1);
		CHECK(fabs(CGRectGetMidY(inBar(second, bar)) - 22) < 1);
		CHECK(inBar(button, bar).size.width == 36 && inBar(second, bar).size.width == 28);
		CHECK(CGRectGetMaxX(inBar(second, bar)) <= CGRectGetMinX(inBar(button, bar)));
		CHECK(CGRectGetMaxX(inBar(button, bar)) <= 600);
		CHECK(CGRectGetMinX(inBar(greedy, bar)) >= 0 && inBar(greedy, bar).size.width > 300);
		CHECK(CGRectGetMaxX(inBar(greedy, bar)) <= CGRectGetMinX(inBar(second, bar)));

		/* A narrower bar takes the room from the view that wants it all; a wider one gives it back. */
		CGFloat before = greedy.bounds.size.width;
		bar.frame = CGRectMake(0, 0, 400, 44);
		layOut(page);
		CHECK(fabs(greedy.bounds.size.width - (before - 200)) < 1);
		bar.frame = CGRectMake(0, 0, 600, 44);
		layOut(page);
		CHECK(fabs(greedy.bounds.size.width - before) < 1);

		/* Views with a frame of their own keep its size, and the title stands in the middle. */
		UIView *title = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 100, 20)], *plain = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 50, 24)];
		UINavigationItem *next = [[UINavigationItem alloc] initWithTitle:@""];
		next.titleView = title;
		next.rightBarButtonItem = [[UIBarButtonItem alloc] initWithCustomView:plain];
		bar.items = @[next];
		layOut(page);
		CHECK(CGRectEqualToRect(inBar(title, bar), CGRectMake(250, 12, 100, 20)));
		CHECK(CGRectEqualToRect(inBar(plain, bar), CGRectMake(542, 10, 50, 24)));
		CHECK(![button isDescendantOfView:bar] && button.superview == nil && greedy.superview == nil);

		/* What the row holds takes its touches, the rest are the bar's. */
		CHECK([bar hitTest:CGPointMake(560, 22) withEvent:nil] == plain);
		CHECK([bar hitTest:CGPointMake(300, 22) withEvent:nil] == title);
		CHECK([bar hitTest:CGPointMake(120, 22) withEvent:nil] == bar);

		puts(failures ? "FAIL" : "PASS");
	}
	return failures != 0;
}
