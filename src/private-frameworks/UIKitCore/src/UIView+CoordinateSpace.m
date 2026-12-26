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

@implementation UIView (UICoordinateSpace)

- (id<UICoordinateSpace>)coordinateSpace { return self; }

/* Spaces that are not views (a screen's) convert through the window that shows
 * the view: a window's scene fills its screen from the origin. */
static UIView *viewOfSpace(id<UICoordinateSpace> space)
{
	return [(id)space isKindOfClass:[UIView class]] ? (UIView *)space : nil;
}

- (CGPoint)convertPoint:(CGPoint)point toCoordinateSpace:(id<UICoordinateSpace>)space
{
	UIView *view = viewOfSpace(space);
	if (view != nil)
		return [self convertPoint:point toView:view];
	return [self convertPoint:point toView:nil];
}

- (CGPoint)convertPoint:(CGPoint)point fromCoordinateSpace:(id<UICoordinateSpace>)space
{
	UIView *view = viewOfSpace(space);
	if (view != nil)
		return [self convertPoint:point fromView:view];
	return [self convertPoint:point fromView:nil];
}

- (CGRect)convertRect:(CGRect)rect toCoordinateSpace:(id<UICoordinateSpace>)space
{
	UIView *view = viewOfSpace(space);
	return [self convertRect:rect toView:view];
}

- (CGRect)convertRect:(CGRect)rect fromCoordinateSpace:(id<UICoordinateSpace>)space
{
	UIView *view = viewOfSpace(space);
	return [self convertRect:rect fromView:view];
}

@end
