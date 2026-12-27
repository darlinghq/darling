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
/* Geometry and rounding functions that applications bind in UIKit without a public declaration.
 *
 * Arguments and results: found by calling the functions on macOS 26.7.3 with different values.  A view outside a
 * window uses the main screen's scale.  Not measured: a view in a window, screens other than the main one, negative
 * scales, and rounding a rectangle with a negative size.
 * The measurements were made on x86-64, where the place of a scale or inset among rectangles makes no difference; the
 * order of these arguments in the UIRectCentered...Scale functions and UIRectInset is inferred from the names.
 * Test: tests/src/uikit_private_geometry.m */
#import "UIKitPrivate.h"
#include <math.h>

/* A scale of 0 stands for the main screen's. */
static CGFloat usableScale(CGFloat scale) { return scale != 0 ? scale : [[UIScreen mainScreen] scale]; }

static CGFloat viewScale(UIView *view) { return usableScale([[[view window] screen] scale]); }

CGFloat UIRoundToScale(CGFloat value, CGFloat scale)
{
	scale = usableScale(scale);
	return round(value * scale) / scale;
}

CGFloat UICeilToScale(CGFloat value, CGFloat scale)
{
	scale = usableScale(scale);
	return ceil(value * scale) / scale;
}

CGFloat UIRoundToScreenScale(CGFloat value, UIScreen *screen) { return UIRoundToScale(value, [screen scale]); }

CGFloat UIRoundToViewScale(CGFloat value, UIView *view) { return UIRoundToScale(value, viewScale(view)); }

CGFloat UICeilToViewScale(CGFloat value, UIView *view) { return UICeilToScale(value, viewScale(view)); }

CGFloat UIFloorToViewScale(CGFloat value, UIView *view)
{
	CGFloat scale = viewScale(view);
	return floor(value * scale) / scale;
}

CGPoint UIPointRoundToViewScale(CGPoint point, UIView *view)
{
	return CGPointMake(UIRoundToViewScale(point.x, view), UIRoundToViewScale(point.y, view));
}

/* Rounds the edges, not the size. */
CGRect UIRectRoundToViewScale(CGRect rect, UIView *view)
{
	CGPoint origin = UIPointRoundToViewScale(rect.origin, view);
	CGPoint end = UIPointRoundToViewScale(CGPointMake(CGRectGetMaxX(rect), CGRectGetMaxY(rect)), view);
	return CGRectMake(origin.x, origin.y, end.x - origin.x, end.y - origin.y);
}

CGPoint UIRectGetCenter(CGRect rect) { return CGPointMake(CGRectGetMidX(rect), CGRectGetMidY(rect)); }

CGFloat UIDistanceBetweenPoints(CGPoint a, CGPoint b) { return hypot(b.x - a.x, b.y - a.y); }

CGRect UIRectCenteredXInRectScale(CGRect rect, CGRect bounds, CGFloat scale)
{
	rect.origin.x = UIRoundToScale(bounds.origin.x + (bounds.size.width - rect.size.width) / 2, scale);
	return rect;
}

CGRect UIRectCenteredYInRectScale(CGRect rect, CGRect bounds, CGFloat scale)
{
	rect.origin.y = UIRoundToScale(bounds.origin.y + (bounds.size.height - rect.size.height) / 2, scale);
	return rect;
}

CGRect UIRectCenteredIntegralRectScale(CGRect rect, CGRect bounds, CGFloat scale)
{
	return UIRectCenteredYInRectScale(UIRectCenteredXInRectScale(rect, bounds, scale), bounds, scale);
}

CGRect UIRectCenteredYInRect(CGRect rect, CGRect bounds) { return UIRectCenteredYInRectScale(rect, bounds, 1); }

CGRect UIRectCenteredIntegralRect(CGRect rect, CGRect bounds) { return UIRectCenteredIntegralRectScale(rect, bounds, 1); }

/* The result can have a negative size. */
CGRect UIRectInset(CGRect rect, CGFloat top, CGFloat right, CGFloat bottom, CGFloat left)
{
	return CGRectMake(rect.origin.x + left, rect.origin.y + top, rect.size.width - left - right,
	                  rect.size.height - top - bottom);
}

UIEdgeInsets UIEdgeInsetsReplace(UIEdgeInsets insets, UIEdgeInsets other, UIRectEdge edges)
{
	return UIEdgeInsetsMake((edges & UIRectEdgeTop) ? other.top : insets.top,
	                        (edges & UIRectEdgeLeft) ? other.left : insets.left,
	                        (edges & UIRectEdgeBottom) ? other.bottom : insets.bottom,
	                        (edges & UIRectEdgeRight) ? other.right : insets.right);
}

UIEdgeInsets UIEdgeInsetsMakeWithEdges(CGFloat value, UIRectEdge edges)
{
	return UIEdgeInsetsReplace(UIEdgeInsetsZero, UIEdgeInsetsMake(value, value, value, value), edges);
}

UIEdgeInsets UIEdgeInsetsAdd(UIEdgeInsets a, UIEdgeInsets b, UIRectEdge edges)
{
	UIEdgeInsets sum = UIEdgeInsetsMake(a.top + b.top, a.left + b.left, a.bottom + b.bottom, a.right + b.right);
	return UIEdgeInsetsReplace(a, sum, edges);
}

UIEdgeInsets UIEdgeInsetsSubtract(UIEdgeInsets a, UIEdgeInsets b, UIRectEdge edges)
{
	return UIEdgeInsetsAdd(a, UIEdgeInsetsMake(-b.top, -b.left, -b.bottom, -b.right), edges);
}

NSString *_NSStringFromUIRectEdge(UIRectEdge edges)
{
	if (edges == UIRectEdgeNone)
		return @"none";
	if (edges == UIRectEdgeAll)
		return @"all";
	NSMutableArray *names = [NSMutableArray array];
	if (edges & UIRectEdgeTop)
		[names addObject:@"top"];
	if (edges & UIRectEdgeLeft)
		[names addObject:@"left"];
	if (edges & UIRectEdgeBottom)
		[names addObject:@"bottom"];
	if (edges & UIRectEdgeRight)
		[names addObject:@"right"];
	return [names componentsJoinedByString:@" | "];
}
