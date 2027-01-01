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

/* The contents of a view with a given frame are solved apart from what is around
 * it: what is asked again after a change elsewhere, and that every way in which
 * the two do depend on each other still counts. */
#import <UIKit/UIKit.h>

static int failures;

#define CHECK(what, ok) do { BOOL good_ = (ok); printf("%s %s\n", good_ ? "ok  " : "FAIL", what); failures += !good_; } while (0)

static BOOL hasFrame(UIView *view, CGFloat x, CGFloat y, CGFloat w, CGFloat h)
{
	CGRect f = view.frame;
	if (f.origin.x == x && f.origin.y == y && f.size.width == w && f.size.height == h)
		return YES;
	printf("     frame %g %g %g %g\n", f.origin.x, f.origin.y, f.size.width, f.size.height);
	return NO;
}

@interface Sized : UIView {
@public
	int asked;
	CGSize size;
}
@end
@implementation Sized
- (CGSize)intrinsicContentSize
{
	asked++;
	return size;
}
@end

static Sized *addSized(UIView *view, CGFloat w, CGFloat h)
{
	Sized *sized = [[Sized alloc] init];
	sized->size = CGSizeMake(w, h);
	sized.translatesAutoresizingMaskIntoConstraints = NO;
	[view addSubview:sized];
	return sized;
}

static UIView *addPlain(UIView *view, CGRect frame, UIViewAutoresizing mask)
{
	UIView *plain = [[UIView alloc] initWithFrame:frame];
	plain.autoresizingMask = mask;
	[view addSubview:plain];
	return plain;
}

static void pin(UIView *view, UIView *to, CGFloat left, CGFloat top)
{
	[view.leadingAnchor constraintEqualToAnchor:to.leadingAnchor constant:left].active = YES;
	[view.topAnchor constraintEqualToAnchor:to.topAnchor constant:top].active = YES;
}

static void fill(UIView *view, UIView *to, CGFloat margin)
{
	pin(view, to, margin, margin);
	[view.trailingAnchor constraintEqualToAnchor:to.trailingAnchor constant:-margin].active = YES;
	[view.bottomAnchor constraintEqualToAnchor:to.bottomAnchor constant:-margin].active = YES;
}

/* Without a window macOS lays out only what is marked. */
static void mark(UIView *view)
{
	[view setNeedsLayout];
	for (UIView *subview in view.subviews)
		mark(subview);
}

static void layOut(UIView *view)
{
	mark(view);
	[view layoutIfNeeded];
}

int main(void)
{
	@autoreleasepool {
		const UIViewAutoresizing both = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
		UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 400, 300)];
		UIView *left = addPlain(root, CGRectMake(0, 0, 200, 300), both);
		UIView *right = addPlain(root, CGRectMake(200, 0, 200, 300), both);
		Sized *a = addSized(left, 50, 20), *b = addSized(right, 60, 30);
		pin(a, left, 10, 10);
		pin(b, right, 5, 5);
		layOut(root);
		CHECK("both are placed", hasFrame(a, 10, 10, 50, 20) && hasFrame(b, 5, 5, 60, 30));

		a->asked = b->asked = 0;
		a->size = CGSizeMake(70, 20);
		[a invalidateIntrinsicContentSize];
		layOut(root);
		CHECK("a new size is used", hasFrame(a, 10, 10, 70, 20));
		CHECK("it is asked for", a->asked > 0);
		CHECK("the other view is not asked", b->asked == 0);

		b->asked = 0;
		Sized *more = addSized(left, 5, 5);
		pin(more, a, 0, 40);
		layOut(root);
		CHECK("a view added next to the first", hasFrame(more, 10, 50, 5, 5));
		CHECK("the other view is not asked for that", b->asked == 0);

		/* The frame of the area follows its superview, its contents follow it. */
		UIView *wide = addSized(right, UIViewNoIntrinsicMetric, 10);
		[wide.leadingAnchor constraintEqualToAnchor:right.leadingAnchor constant:20].active = YES;
		[wide.trailingAnchor constraintEqualToAnchor:right.trailingAnchor constant:-20].active = YES;
		[wide.bottomAnchor constraintEqualToAnchor:right.bottomAnchor].active = YES;
		layOut(root);
		CHECK("filled between the edges", hasFrame(wide, 20, 290, 160, 10));
		root.frame = CGRectMake(0, 0, 600, 400);
		layOut(root);
		CHECK("the area grew", right.frame.size.width == 400 && right.frame.size.height == 400);
		CHECK("so did its contents", hasFrame(wide, 20, 390, 360, 10));

		/* A constraint from outside reaches into the areas, and leaves them again. */
		NSLayoutConstraint *across = [b.topAnchor constraintEqualToAnchor:a.bottomAnchor constant:7];
		NSLayoutConstraint *old = nil;
		for (NSLayoutConstraint *each in right.constraints)
			if (each.firstItem == b && each.firstAttribute == NSLayoutAttributeTop)
				old = each;
		old.active = NO;
		across.active = YES;
		layOut(root);
		CHECK("placed across the areas", hasFrame(b, 5, 37, 60, 30));
		a->size.height = 50;
		[a invalidateIntrinsicContentSize];
		layOut(root);
		CHECK("a change on the other side", hasFrame(b, 5, 67, 60, 30));
		across.active = NO;
		old.active = YES;
		layOut(root);
		CHECK("placed in its own area again", hasFrame(b, 5, 5, 60, 30));

		/* A view that constraints size is no such area: it follows what is inside of a view that fills it. */
		UIView *outer = addSized(root, UIViewNoIntrinsicMetric, UIViewNoIntrinsicMetric);
		pin(outer, root, 100, 100);
		UIView *filling = addPlain(outer, CGRectZero, both);
		Sized *content = addSized(filling, 90, 45);
		fill(content, filling, 0);
		CGSize fitting = [outer systemLayoutSizeFittingSize:UILayoutFittingCompressedSize];
		CHECK("fits the contents of a filling view", fitting.width == 90 && fitting.height == 45);

		/* Its superview's frame is given now, then solved again. */
		UIView *switched = addPlain(root, CGRectMake(0, 200, 100, 100), UIViewAutoresizingNone);
		UIView *inner = addPlain(switched, CGRectMake(0, 0, 100, 100), both);
		Sized *deep = addSized(inner, 30, 30);
		fill(deep, inner, 5);
		layOut(root);
		CHECK("inside a given frame", hasFrame(deep, 5, 5, 90, 90));
		switched.translatesAutoresizingMaskIntoConstraints = NO;
		pin(switched, root, 0, 200);
		[switched.widthAnchor constraintEqualToConstant:60].active = YES;
		[switched.heightAnchor constraintEqualToConstant:50].active = YES;
		layOut(root);
		CHECK("inside a solved frame", hasFrame(switched, 0, 200, 60, 50) && hasFrame(deep, 5, 5, 50, 40));

		/* Moved elsewhere, and laid out while on its own. */
		[inner removeFromSuperview];
		inner.frame = CGRectMake(0, 0, 210, 110);
		layOut(inner);
		CHECK("laid out on its own", hasFrame(deep, 5, 5, 200, 100));
		[left addSubview:inner];
		inner.frame = CGRectMake(0, 0, 110, 60);
		layOut(root);
		CHECK("and in another view", hasFrame(deep, 5, 5, 100, 50));

		/* Margins and guides of an area. */
		Sized *inMargin = addSized(right, 10, 10);
		[inMargin.leadingAnchor constraintEqualToAnchor:right.layoutMarginsGuide.leadingAnchor].active = YES;
		[inMargin.topAnchor constraintEqualToAnchor:right.topAnchor constant:50].active = YES;
		right.layoutMargins = UIEdgeInsetsMake(0, 33, 0, 0);
		layOut(root);
		CHECK("at the margin", hasFrame(inMargin, 33, 50, 10, 10));
		right.layoutMargins = UIEdgeInsetsMake(0, 44, 0, 0);
		layOut(root);
		CHECK("at the new margin", hasFrame(inMargin, 44, 50, 10, 10));
	}
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
