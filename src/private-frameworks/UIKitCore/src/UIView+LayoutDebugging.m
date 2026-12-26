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
#import "UIKitPrivate.h"

/* The active constraints on an item along an axis.  Constraints an item's
 * siblings have among themselves are not followed. */
static NSArray *constraintsOf(id item, UIView *view, UILayoutConstraintAxis axis)
{
	NSMutableArray *result = [NSMutableArray array];
	for (UIView *each = view; each != nil; each = [each superview])
		for (NSLayoutConstraint *constraint in [each constraints]) {
			id first = [constraint firstItem], second = [constraint secondItem];
			NSLayoutAttribute attribute = first == item ? [constraint firstAttribute] : [constraint secondAttribute];
			if ((first != item && second != item) || ![constraint isActive])
				continue;
			BOOL vertical = attribute == NSLayoutAttributeTop || attribute == NSLayoutAttributeBottom
			    || attribute == NSLayoutAttributeHeight || attribute == NSLayoutAttributeCenterY
			    || attribute == NSLayoutAttributeFirstBaseline || attribute == NSLayoutAttributeLastBaseline;
			if (vertical == (axis == UILayoutConstraintAxisVertical))
				[result addObject:constraint];
		}
	return result;
}

/* Whether a layout is ambiguous is not analysed: the answer is NO, and there is
 * nothing to exercise. */
@implementation UIView (UIConstraintBasedLayoutDebugging)
- (NSArray *)constraintsAffectingLayoutForAxis:(UILayoutConstraintAxis)axis { return constraintsOf(self, self, axis); }
- (BOOL)hasAmbiguousLayout { return NO; }
- (void)exerciseAmbiguityInLayout {}
@end

@implementation UILayoutGuide (UIConstraintBasedLayoutDebugging)
- (NSArray *)constraintsAffectingLayoutForAxis:(UILayoutConstraintAxis)axis
{
	return constraintsOf(self, [self owningView], axis);
}
- (BOOL)hasAmbiguousLayout { return NO; }
@end
