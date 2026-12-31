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

/* Which changes have the constraints solved: only those of something the solution
 * depends on. Setting what is set already, asking for a layout or for
 * -updateConstraints alone, hiding a view and scrolling do not. The calls and
 * frames checked are those of macOS 27.3 (Mac Catalyst), but for what follows
 * "statistics == NULL": how often the solver runs is only known for Darling, and
 * the views here are in no window, where macOS had not set the new frames yet. */
#import <UIKit/UIKit.h>
#include <dlfcn.h>

static int failures;

#define CHECK(what, ok) do { BOOL good_ = (ok); printf("%s %s: %s\n", good_ ? "ok  " : "FAIL", what, #ok); failures += !good_; } while (0)

typedef struct { uint64_t passes, rebuilds, tierSolves, unchanged; } SolveCounts;
static SolveCounts (*statistics)(id root, int kind);

@interface Counted : UIView {
@public
	int asked, laidOut, updated;
	CGSize size;
}
@end

@implementation Counted
- (CGSize)intrinsicContentSize { asked++; return size; }
- (void)layoutSubviews { laidOut++; [super layoutSubviews]; }
- (void)updateConstraints { updated++; [super updateConstraints]; }
@end

static UIView *root;
static Counted *leaf;
static UIScrollView *scroll;
static uint64_t passes, solves;

/* The passes, and those that had something to solve, of the hierarchy and of the scroll view's contents. */
static void count(uint64_t *all, uint64_t *solving)
{
	*all = *solving = 0;
	if (statistics == NULL)
		return;
	UIView *roots[] = { root, scroll };
	for (int i = 0; i < 2; i++) {
		SolveCounts counts = statistics(roots[i], 0);
		*all += counts.passes;
		*solving += counts.passes - counts.unchanged;
	}
}

static void begin(void)
{
	[root layoutIfNeeded];
	[root layoutIfNeeded];
	leaf->asked = leaf->laidOut = leaf->updated = 0;
	count(&passes, &solves);
}

static BOOL passMade(void)
{
	[root layoutIfNeeded];
	uint64_t all, solving;
	count(&all, &solving);
	return all != passes;
}

static BOOL solved(void)
{
	[root layoutIfNeeded];
	uint64_t all, solving;
	count(&all, &solving);
	return statistics == NULL || solving != solves;
}

static Counted *add(UIView *to, CGFloat width, CGFloat height)
{
	Counted *view = [[Counted alloc] init];
	view->size = CGSizeMake(width, height);
	view.translatesAutoresizingMaskIntoConstraints = NO;
	if ([to isKindOfClass:[UIStackView class]])
		[(UIStackView *)to addArrangedSubview:view];
	else
		[to addSubview:view];
	return view;
}

int main(void)
{
	@autoreleasepool {
		statistics = (SolveCounts (*)(id, int))dlsym(RTLD_DEFAULT, "DarlingLayoutSolveStatistics");
		root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 400, 400)];
		Counted *box = add(root, -1, -1);
		leaf = add(box, 50, 20);
		Counted *next = add(box, 30, 10);
		NSLayoutConstraint *width = [box.widthAnchor constraintEqualToConstant:300];
		UIStackView *stack = [[UIStackView alloc] init];
		stack.translatesAutoresizingMaskIntoConstraints = NO;
		[root addSubview:stack];
		Counted *first = add(stack, 20, 20), *second = add(stack, 25, 20);
		UILabel *label = [[UILabel alloc] init];
		label.font = [UIFont monospacedDigitSystemFontOfSize:17 weight:UIFontWeightRegular];
		label.text = @"11";
		label.translatesAutoresizingMaskIntoConstraints = NO;
		[box addSubview:label];
		scroll = [[UIScrollView alloc] initWithFrame:CGRectMake(0, 300, 100, 100)];
		scroll.contentSize = CGSizeMake(100, 1000);
		[root addSubview:scroll];
		UIView *fixed = [[UIView alloc] initWithFrame:CGRectMake(10, 200, 30, 30)];
		[scroll addSubview:fixed];
		Counted *tied = add(scroll, 20, 20);
		[NSLayoutConstraint activateConstraints:@[
			[box.leadingAnchor constraintEqualToAnchor:root.leadingAnchor],
			[box.topAnchor constraintEqualToAnchor:root.topAnchor],
			[box.heightAnchor constraintEqualToConstant:200],
			width,
			[leaf.leadingAnchor constraintEqualToAnchor:box.leadingAnchor],
			[leaf.topAnchor constraintEqualToAnchor:box.topAnchor],
			[next.leadingAnchor constraintEqualToAnchor:leaf.trailingAnchor],
			[next.topAnchor constraintEqualToAnchor:box.topAnchor],
			[label.leadingAnchor constraintEqualToAnchor:box.leadingAnchor],
			[label.bottomAnchor constraintEqualToAnchor:box.bottomAnchor],
			[stack.leadingAnchor constraintEqualToAnchor:root.leadingAnchor],
			[stack.topAnchor constraintEqualToAnchor:root.topAnchor constant:250],
			[tied.leadingAnchor constraintEqualToAnchor:fixed.trailingAnchor constant:5],
			[tied.topAnchor constraintEqualToAnchor:fixed.topAnchor constant:3],
		]];

		begin();
		CHECK("nothing", !passMade() && leaf->laidOut == 0 && leaf->asked == 0);
		begin(); leaf.layer.opacity = 0.5; leaf.layer.backgroundColor = UIColor.redColor.CGColor;
		CHECK("a change of the layer alone", !passMade() && leaf->laidOut == 0 && leaf->asked == 0);
		begin(); [leaf setNeedsLayout];
		CHECK("-setNeedsLayout", !passMade() && leaf->laidOut == 1 && leaf->asked == 0);
		begin(); [leaf setNeedsUpdateConstraints];
		CHECK("-setNeedsUpdateConstraints", !passMade() && leaf->updated == 1 && leaf->asked == 0);
		begin(); leaf.hidden = YES; leaf.hidden = NO;
		CHECK("-setHidden:", !passMade() && leaf->asked == 0);
		begin(); width.constant = 300;
		CHECK("the same constant", !passMade() && leaf->asked == 0);
		begin(); width.priority = UILayoutPriorityRequired;
		CHECK("the same priority", !passMade() && leaf->asked == 0);
		begin(); width.active = YES;
		CHECK("active already", !passMade() && leaf->asked == 0);
		begin(); leaf.frame = leaf.frame;
		CHECK("the same frame", !passMade() && leaf->asked == 0);
		begin();
		[leaf setContentHuggingPriority:[leaf contentHuggingPriorityForAxis:UILayoutConstraintAxisHorizontal]
		                        forAxis:UILayoutConstraintAxisHorizontal];
		[leaf setContentCompressionResistancePriority:[leaf contentCompressionResistancePriorityForAxis:UILayoutConstraintAxisVertical]
		                                      forAxis:UILayoutConstraintAxisVertical];
		CHECK("the same priorities of the content", !passMade() && leaf->asked == 0);
		begin(); leaf.insetsLayoutMarginsFromSafeArea = YES; leaf.layoutMargins = leaf.layoutMargins;
		CHECK("the same margins", !passMade() && leaf->asked == 0);
		begin();
		stack.spacing = stack.spacing; stack.axis = stack.axis; stack.distribution = stack.distribution;
		stack.alignment = stack.alignment; stack.layoutMarginsRelativeArrangement = NO; stack.baselineRelativeArrangement = NO;
		CHECK("the same arrangement", !passMade() && leaf->asked == 0);
		begin(); [leaf invalidateIntrinsicContentSize];
		CHECK("the same intrinsic size", !passMade() && leaf->asked == 1);
		begin(); label.text = @"11";
		CHECK("the same text", !passMade() && leaf->asked == 0);
		begin(); label.text = @"22";
		CHECK("a text of the same size", !passMade() && leaf->asked == 0);
		begin(); scroll.contentOffset = CGPointMake(7, 100);
		CHECK("scrolling", !passMade() && tied.frame.origin.x == 45 && tied.frame.origin.y == 203);

		begin(); tied->size = CGSizeMake(22, 22); [tied invalidateIntrinsicContentSize];
		CHECK("another size in a view that is scrolled", solved() && tied.frame.origin.x == 45 && tied.frame.origin.y == 203
		      && (statistics == NULL || tied.frame.size.width == 22));
		begin(); leaf->size.width = 70; [leaf invalidateIntrinsicContentSize];
		CHECK("another intrinsic size", solved() && (statistics == NULL || (leaf.frame.size.width == 70 && next.frame.origin.x == 70)));
		CGFloat before = label.frame.size.width;
		begin(); label.text = @"2222";
		CHECK("a text of another size", solved() && (statistics == NULL || label.frame.size.width > before));
		begin(); width.constant = 310;
		CHECK("another constant", solved() && (statistics == NULL || box.frame.size.width == 310));
		begin(); first.hidden = YES;
		CHECK("hiding an arranged view", solved() && (statistics == NULL || (second.frame.origin.x == 0 && stack.frame.size.width == 25)));
		begin(); first.hidden = NO;
		CHECK("showing it", solved() && (statistics == NULL || (second.frame.origin.x == 20 && stack.frame.size.width == 45)));
		begin(); stack.spacing = 3;
		CHECK("another spacing", solved() && (statistics == NULL || second.frame.origin.x == 23));
		begin(); first->size.width = 40; [first invalidateIntrinsicContentSize];
		CHECK("another size of an arranged view", solved() && (statistics == NULL || second.frame.origin.x == 43));
		begin(); leaf.translatesAutoresizingMaskIntoConstraints = YES; leaf.frame = CGRectMake(0, 0, 65, 20);
		CHECK("a view placed by its frame", solved() && (statistics == NULL || next.frame.origin.x == 65));
		printf(failures ? "FAIL\n" : "PASS\n");
	}
	return failures != 0;
}
