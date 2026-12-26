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
/* The margin attributes of constraints follow layoutMargins; the standard space of
 * the visual format to a superview is its margin. Values observed on macOS 26.7.3. */
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static UIView *view(UIView *superview)
{
	UIView *v = [UIView new];
	v.translatesAutoresizingMaskIntoConstraints = NO;
	[superview addSubview:v];
	return v;
}

static NSLayoutConstraint *pin(id a, NSLayoutAttribute x, id b, NSLayoutAttribute y, CGFloat constant)
{
	NSLayoutConstraint *c = [NSLayoutConstraint constraintWithItem:a attribute:x relatedBy:NSLayoutRelationEqual
	                                                        toItem:b attribute:y multiplier:1 constant:constant];
	c.active = YES;
	return c;
}

static void size(UIView *v, CGFloat width, CGFloat height)
{
	pin(v, NSLayoutAttributeWidth, nil, NSLayoutAttributeNotAnAttribute, width);
	pin(v, NSLayoutAttributeHeight, nil, NSLayoutAttributeNotAnAttribute, height);
}

int main(void)
{
	@autoreleasepool {
		UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 600, 600)];
		for (int rtl = 0; rtl < 2; rtl++) {
			UIView *p = [[UIView alloc] initWithFrame:CGRectMake(50, 100, 300, 300)];
			if (rtl)
				p.semanticContentAttribute = UISemanticContentAttributeForceRightToLeft;
			[window addSubview:p];
			p.layoutMargins = UIEdgeInsetsMake(10, 20, 30, 40);

			UIView *a = view(p);
			pin(a, NSLayoutAttributeTop, p, NSLayoutAttributeTopMargin, 0);
			pin(a, NSLayoutAttributeLeft, p, NSLayoutAttributeLeftMargin, 0);
			pin(a, NSLayoutAttributeRight, p, NSLayoutAttributeRightMargin, 0);
			pin(a, NSLayoutAttributeBottom, p, NSLayoutAttributeBottomMargin, 0);
			UIView *b = view(p);
			pin(b, NSLayoutAttributeLeading, p, NSLayoutAttributeLeadingMargin, 0);
			pin(b, NSLayoutAttributeTrailing, p, NSLayoutAttributeTrailingMargin, 0);
			pin(b, NSLayoutAttributeTop, p, NSLayoutAttributeTop, 0);
			pin(b, NSLayoutAttributeHeight, nil, NSLayoutAttributeNotAnAttribute, 5);
			UIView *c = view(p);
			pin(c, NSLayoutAttributeCenterX, p, NSLayoutAttributeCenterXWithinMargins, 0);
			pin(c, NSLayoutAttributeCenterY, p, NSLayoutAttributeCenterYWithinMargins, 0);
			size(c, 10, 10);
			[p layoutIfNeeded];
			CHECK(CGRectEqualToRect(a.frame, CGRectMake(20, 10, 240, 260)));
			CHECK(CGRectEqualToRect(b.frame, CGRectMake(20, 0, 240, 5)));
			CHECK(CGRectEqualToRect(c.frame, CGRectMake(135, 135, 10, 10)));

			p.layoutMargins = UIEdgeInsetsMake(1, 2, 3, 4);
			[p layoutIfNeeded];
			CHECK(CGRectEqualToRect(a.frame, CGRectMake(2, 1, 294, 296)));
			CHECK(CGRectEqualToRect(b.frame, CGRectMake(2, 0, 294, 5)));

			UIView *q = view(p);
			pin(q, NSLayoutAttributeLeft, p, NSLayoutAttributeLeft, 0);
			pin(q, NSLayoutAttributeTop, p, NSLayoutAttributeTop, 0);
			pin(q, NSLayoutAttributeWidth, p, NSLayoutAttributeWidth, 0);
			pin(q, NSLayoutAttributeHeight, p, NSLayoutAttributeHeight, 0);
			q.preservesSuperviewLayoutMargins = YES;
			UIView *r = view(q);
			pin(r, NSLayoutAttributeTop, q, NSLayoutAttributeTopMargin, 0);
			pin(r, NSLayoutAttributeLeft, q, NSLayoutAttributeLeftMargin, 0);
			size(r, 5, 5);
			p.layoutMargins = UIEdgeInsetsMake(15, 25, 3, 4);
			[window layoutIfNeeded];
			CHECK(CGRectEqualToRect(r.frame, CGRectMake(25, 15, 5, 5)));
			[p removeFromSuperview];
		}

		UIView *p = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 300, 300)];
		[window addSubview:p];
		UIView *a = view(p), *b = view(p);
		NSDictionary *views = NSDictionaryOfVariableBindings(a, b);
		NSArray<NSLayoutConstraint *> *made = [NSLayoutConstraint constraintsWithVisualFormat:@"H:|-[a]-[b]-|" options:0 metrics:nil views:views];
		CHECK(made.count == 3);
		CHECK(made[0].firstAttribute == NSLayoutAttributeLeading && made[0].secondAttribute == NSLayoutAttributeLeadingMargin && made[0].constant == 0);
		CHECK(made[1].constant == 8);
		CHECK(made[2].firstAttribute == NSLayoutAttributeTrailingMargin && made[2].secondAttribute == NSLayoutAttributeTrailing && made[2].constant == 0);
		made = [NSLayoutConstraint constraintsWithVisualFormat:@"V:|-[a]-|" options:0 metrics:nil views:views];
		CHECK(made[0].secondAttribute == NSLayoutAttributeTopMargin && made[1].firstAttribute == NSLayoutAttributeBottomMargin);
		made = [NSLayoutConstraint constraintsWithVisualFormat:@"H:|-20-[a]" options:0 metrics:nil views:views];
		CHECK(made[0].secondAttribute == NSLayoutAttributeLeading && made[0].constant == 20);

		UILayoutGuide *guide = p.layoutMarginsGuide;
		pin(a, NSLayoutAttributeTop, guide, NSLayoutAttributeTopMargin, 0);
		pin(a, NSLayoutAttributeLeft, p, NSLayoutAttributeLeftMargin, 0);
		size(a, 5, 5);
		[p layoutIfNeeded];
		CHECK(CGRectEqualToRect(a.frame, CGRectMake(8, 8, 5, 5)));

		BOOL raised = NO;
		NSLayoutConstraint *unknown = [NSLayoutConstraint constraintWithItem:b attribute:(NSLayoutAttribute)99 relatedBy:NSLayoutRelationEqual
		                                                               toItem:p attribute:NSLayoutAttributeLeft multiplier:1 constant:0];
		@try {
			unknown.active = YES;
		} @catch (NSException *e) {
			raised = [e.name isEqualToString:NSInternalInconsistencyException];
		}
		CHECK(raised && !unknown.active);
		pin(a, NSLayoutAttributeWidth, nil, NSLayoutAttributeNotAnAttribute, 5);
		[p layoutIfNeeded];
		CHECK(a.frame.size.width == 5);
		printf("PASS\n");
	}
	return 0;
}
