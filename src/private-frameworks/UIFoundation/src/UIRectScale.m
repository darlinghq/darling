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
/* Pixel alignment functions that applications bind without a public declaration; AppKit and UIKit re-export them.
 * Results: found by calling them on macOS 26 with different values. */
#import <CoreGraphics/CoreGraphics.h>
#include <math.h>

/* The smallest rectangle on pixel boundaries that holds rect. */
CGRect UIRectIntegralWithScale(CGRect rect, CGFloat scale)
{
	const CGFloat tolerance = 0.0001; /* pixels: an edge this close to a boundary counts as on it */
	if (CGRectIsNull(rect))
		return rect;
	CGFloat left = floor(rect.origin.x * scale + tolerance) / scale;
	CGFloat top = floor(rect.origin.y * scale + tolerance) / scale;
	return CGRectMake(left, top, ceil((rect.origin.x + rect.size.width) * scale - tolerance) / scale - left,
	                  ceil((rect.origin.y + rect.size.height) * scale - tolerance) / scale - top);
}

/* rect with its centre at point, moved to the nearest pixel; the size stays. */
CGRect UIRectCenteredAboutPointScale(CGRect rect, CGPoint point, CGFloat scale)
{
	rect.origin.x = round((point.x - rect.size.width / 2) * scale) / scale;
	rect.origin.y = round((point.y - rect.size.height / 2) * scale) / scale;
	return rect;
}
