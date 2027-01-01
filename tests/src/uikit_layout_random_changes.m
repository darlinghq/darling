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

/* The layout engine reads a view again only when UIKit tells it of a change.  After
 * each of many random changes to a view tree has been laid out, everything is read
 * again: that must find nothing the pass before did not know, so nothing is solved
 * and no frame changes.  Arguments: the number of changes, the seed.  Skipped (77)
 * without Darling's engine. */
#import <UIKit/UIKit.h>
#include <dlfcn.h>

typedef struct { uint64_t passes, rebuilds, tierSolves, unchanged; } SolveCounts;
static SolveCounts (*statistics)(id root, int kind);
static void (*everythingChanged)(void);

static uint64_t state;
static unsigned pick(NSUInteger n)
{
	state ^= state << 13; state ^= state >> 7; state ^= state << 17;
	return (unsigned)((state >> 11) % n);
}

@interface Sized : UIView {
@public
	CGSize size;
}
@end
@implementation Sized
- (CGSize)intrinsicContentSize { return size; }
@end

static BOOL isLeaf(UIView *view)
{
	return [view isKindOfClass:[UIControl class]] || [view isKindOfClass:[UILabel class]];
}

static void collect(UIView *view, NSMutableArray<UIView *> *list)
{
	[list addObject:view];
	if (!isLeaf(view))
		for (UIView *subview in view.subviews)
			collect(subview, list);
}

static Sized *newSized(void)
{
	Sized *sized = [[Sized alloc] init];
	sized->size = pick(3) ? CGSizeMake(pick(90), pick(50)) : CGSizeMake(-1, -1);
	return sized;
}

static UIView *newView(void)
{
	UIView *view;
	switch (pick(8)) {
	case 0: {
		UILabel *label = [[UILabel alloc] init];
		label.text = @"some words";
		view = label;
		break;
	}
	case 1: {
		UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
		[button setTitle:@"title" forState:UIControlStateNormal];
		view = button;
		break;
	}
	case 2: {
		UIStackView *stack = [[UIStackView alloc] init];
		for (int i = 0; i < 3; i++)
			[stack addArrangedSubview:newSized()];
		view = stack;
		break;
	}
	case 3: view = [[UIScrollView alloc] init]; break;
	default: view = newSized();
	}
	view.frame = CGRectMake(pick(100), pick(100), 20 + pick(100), 10 + pick(60));
	view.translatesAutoresizingMaskIntoConstraints = pick(4) == 0;
	view.autoresizingMask = pick(3) ? 0 : UIViewAutoresizingFlexibleWidth;
	return view;
}

static UIView *commonAncestor(UIView *a, UIView *b)
{
	while (![b isDescendantOfView:a])
		a = a.superview;
	return a;
}

static void constrain(NSArray<UIView *> *views)
{
	static const NSLayoutAttribute along[] = { NSLayoutAttributeLeading, NSLayoutAttributeTrailing, NSLayoutAttributeCenterX,
	                                           NSLayoutAttributeLeadingMargin };
	static const NSLayoutAttribute down[] = { NSLayoutAttributeTop, NSLayoutAttributeBottom, NSLayoutAttributeCenterY,
	                                          NSLayoutAttributeFirstBaseline };
	UIView *a = views[pick(views.count)], *b = views[pick(views.count)];
	NSLayoutConstraint *constraint;
	if (a == b || pick(3) == 0) {
		constraint = [NSLayoutConstraint constraintWithItem:a attribute:NSLayoutAttributeWidth + pick(2)
		        relatedBy:(NSLayoutRelation)((int)pick(3) - 1) toItem:nil attribute:NSLayoutAttributeNotAnAttribute
		        multiplier:1 constant:pick(150)];
		b = a;
	} else {
		const NSLayoutAttribute *axis = pick(2) ? along : down;
		id to = b;
		if (pick(5) == 0) {
			to = pick(2) ? b.layoutMarginsGuide : b.safeAreaLayoutGuide;
			constraint = [NSLayoutConstraint constraintWithItem:a attribute:axis[pick(3)] relatedBy:NSLayoutRelationEqual
			        toItem:to attribute:axis[pick(3)] multiplier:1 constant:pick(40)];
		} else
			constraint = [NSLayoutConstraint constraintWithItem:a attribute:axis[pick(4)]
			        relatedBy:(NSLayoutRelation)((int)pick(3) - 1) toItem:to attribute:axis[pick(4)] multiplier:1 constant:pick(40)];
	}
	/* Optional ones cannot contradict each other. */
	constraint.priority = 100 + pick(850);
	[commonAncestor(a, b) addConstraint:constraint];
}

static void changeStack(UIStackView *stack)
{
	NSArray<UIView *> *views = stack.arrangedSubviews;
	switch (pick(9)) {
	case 0: stack.spacing = pick(20); break;
	case 1: stack.axis = pick(2) ? UILayoutConstraintAxisVertical : UILayoutConstraintAxisHorizontal; break;
	case 2: stack.distribution = (UIStackViewDistribution)pick(5); break;
	case 3: stack.alignment = (UIStackViewAlignment)pick(4); break;
	case 4: stack.layoutMarginsRelativeArrangement = !stack.layoutMarginsRelativeArrangement; break;
	case 5: if (views.count > 0) [stack setCustomSpacing:pick(20) afterView:views[pick(views.count)]]; break;
	case 6: if (views.count > 0) views[pick(views.count)].hidden = pick(2); break;
	case 7: if (views.count > 1) [views[pick(views.count)] removeFromSuperview]; break;
	case 8: if (views.count < 5) [stack insertArrangedSubview:newSized() atIndex:pick(views.count + 1)]; break;
	}
}

static void change(UIView *root)
{
	NSMutableArray<UIView *> *views = [NSMutableArray array];
	NSMutableArray<NSLayoutConstraint *> *constraints = [NSMutableArray array];
	collect(root, views);
	for (UIView *view in views)
		[constraints addObjectsFromArray:view.constraints];
	UIView *view = views[pick(views.count)];
	NSLayoutConstraint *constraint = constraints.count > 0 ? constraints[pick(constraints.count)] : nil;
	UILayoutConstraintAxis axis = pick(2) ? UILayoutConstraintAxisHorizontal : UILayoutConstraintAxisVertical;
	BOOL arranged = [view.superview isKindOfClass:[UIStackView class]];
	switch (pick(25)) {
	case 0: case 1: constraint.constant = pick(120); break;
	case 2: if (constraint.priority < UILayoutPriorityRequired) constraint.priority = 100 + pick(850); break;
	case 3: if (constraint.priority < UILayoutPriorityRequired) constraint.active = NO; break;
	case 4: case 5: case 6: constrain(views); break;
	case 7:
		if ([view isKindOfClass:[Sized class]]) {
			((Sized *)view)->size = CGSizeMake(pick(100), pick(60));
			[view invalidateIntrinsicContentSize];
		}
		break;
	case 8: [view invalidateIntrinsicContentSize]; break;
	case 9: [view setContentHuggingPriority:100 + pick(800) forAxis:axis]; break;
	case 10: [view setContentCompressionResistancePriority:100 + pick(800) forAxis:axis]; break;
	case 11: view.frame = CGRectMake(pick(100), pick(100), 10 + pick(300), 10 + pick(200)); break;
	case 12: if (view != root && !arranged) view.translatesAutoresizingMaskIntoConstraints = !view.translatesAutoresizingMaskIntoConstraints; break;
	case 13: case 14:
		if (views.count < 40 && !isLeaf(view) && ![view isKindOfClass:[UIStackView class]])
			[view insertSubview:newView() atIndex:pick(view.subviews.count + 1)];
		break;
	case 15: if (view != root && !arranged && views.count > 8) [view removeFromSuperview]; break;
	case 16: if (view != root) [view.superview bringSubviewToFront:view]; break;
	case 17: if ([view isKindOfClass:[UILabel class]]) ((UILabel *)view).text = pick(2) ? @"other words, more of them" : @"few"; break;
	case 18: if ([view isKindOfClass:[UIButton class]]) [(UIButton *)view setTitle:pick(2) ? @"a longer title" : @"t" forState:UIControlStateNormal]; break;
	case 19: case 20: case 21:
		for (UIView *stack in views)
			if ([stack isKindOfClass:[UIStackView class]] && pick(2)) {
				changeStack((UIStackView *)stack);
				break;
			}
		break;
	case 22: view.layoutMargins = UIEdgeInsetsMake(pick(20), pick(20), pick(20), pick(20)); break;
	case 23: view.preservesSuperviewLayoutMargins = pick(2); break;
	case 24:
		if ([view isKindOfClass:[UIScrollView class]])
			((UIScrollView *)view).contentOffset = CGPointMake(pick(30), pick(30));
		else
			view.hidden = !view.hidden;
		break;
	}
}

/* Of all the areas the hierarchy is solved in. */
static SolveCounts counts(UIView *root)
{
	SolveCounts all = { 0, 0, 0, 0 };
	NSMutableArray<UIView *> *views = [NSMutableArray array];
	collect(root, views);
	for (UIView *view in views) {
		SolveCounts one = statistics(view, 0);
		all.passes += one.passes;
		all.rebuilds += one.rebuilds;
		all.tierSolves += one.tierSolves;
	}
	return all;
}

static NSArray<NSValue *> *frames(UIView *root)
{
	NSMutableArray<UIView *> *views = [NSMutableArray array];
	NSMutableArray<NSValue *> *result = [NSMutableArray array];
	collect(root, views);
	for (UIView *view in views)
		[result addObject:[NSValue valueWithCGRect:view.frame]];
	return result;
}

/* Has every area solved again, by a change that is taken back.  Returns whether there was nothing to solve. */
static BOOL solveAll(UIView *root)
{
	NSMutableArray<UIView *> *views = [NSMutableArray array];
	collect(root, views);
	for (UIView *view in views)
		for (NSLayoutConstraint *constraint in view.constraints) {
			CGFloat constant = constraint.constant;
			constraint.constant = constant + 1;
			constraint.constant = constant;
		}
	SolveCounts before = counts(root);
	[root layoutIfNeeded];
	SolveCounts after = counts(root);
	return after.tierSolves == before.tierSolves && after.rebuilds == before.rebuilds;
}

int main(int argc, char **argv)
{
	int count = argc > 1 ? atoi(argv[1]) : 1500, failures = 0, compared = 0, solved = 0;
	unsigned first = argc > 2 ? atoi(argv[2]) : 1;
	@autoreleasepool {
		statistics = (SolveCounts (*)(id, int))dlsym(RTLD_DEFAULT, "DarlingLayoutSolveStatistics");
		everythingChanged = (void (*)(void))dlsym(RTLD_DEFAULT, "DarlingLayoutInputsChanged");
	}
	if (statistics == NULL || everythingChanged == NULL) {
		printf("SKIP: needs the statistics of Darling's layout engine\n");
		return 77;
	}
	for (unsigned seed = first; seed < first + 10 && failures < 5; seed++) {
		@autoreleasepool {
			state = seed * 0x9e3779b97f4a7c15ull + 1;
			UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 500, 400)];
			for (int i = 0; i < 6; i++)
				[root addSubview:newView()];
			for (int step = 0; step < count / 10 && failures < 5; step++) {
				@autoreleasepool {
					for (unsigned i = 0, n = 1 + pick(3); i < n; i++)
						change(root);
					uint64_t start = counts(root).tierSolves;
					[root layoutIfNeeded];
					solved += counts(root).tierSolves != start;
					/* The frames that a pass sets can be what the next one starts from, for a view that keeps
					 * its place.  Passes are made until there is nothing left to solve. */
					BOOL settled = NO;
					for (int i = 0; i < 8 && !settled; i++)
						settled = solveAll(root);
					if (!settled)
						continue;
					NSArray *old = frames(root);
					uint64_t passes = counts(root).passes;
					everythingChanged();
					BOOL same = solveAll(root);
					compared += counts(root).passes != passes;
					if (!same || ![old isEqualToArray:frames(root)]) {
						printf("FAIL seed %u, step %d: %s\n", seed, step, same ? "other frames" : "reading everything found a change");
						failures++;
					}
				}
			}
		}
	}
	printf("%d changes solved, %d passes that read everything\n", solved, compared);
	if (compared < count / 2 || solved < count / 4) {
		printf("FAIL too few\n");
		failures++;
	}
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures != 0;
}
