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

// The arithmetic of frame buffers and damage, shared by both ends (see WKR_MSG_SURFACE): plain C
// for clang and the ppc GCC.

#ifndef WKR_SURFACE_H
#define WKR_SURFACE_H

#include <math.h>
#include <stdint.h>

// The most pixels a frame buffer has in one direction; a larger view shows its top left part.
#define WKR_SURFACE_MAX_PIXELS 8192u
#define WKR_SCALE_MAX 4.0

typedef struct WKRPixelRect {
	uint32_t x, y, width, height;   // top row first; empty when width or height is 0
} WKRPixelRect;

static __inline__ double WKRSurfaceScale(double scale)
{
	return (scale > 0.0 && scale <= WKR_SCALE_MAX) ? scale : 1.0;
}

// The pixels of a view extent in points, at least 1.
static __inline__ uint32_t WKRSurfacePixels(double points, double scale)
{
	double pixels = ceil(points * WKRSurfaceScale(scale));
	if (!(pixels >= 1.0))
		return 1;
	return pixels >= (double) WKR_SURFACE_MAX_PIXELS ? WKR_SURFACE_MAX_PIXELS : (uint32_t) pixels;
}

static __inline__ int WKRPixelRectIsEmpty(WKRPixelRect r)
{
	return r.width == 0 || r.height == 0;
}

static __inline__ WKRPixelRect WKRPixelRectMake(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
	WKRPixelRect r;
	r.x = x;
	r.y = y;
	r.width = width;
	r.height = height;
	return r;
}

// The smallest pixel rectangle covering a rectangle in points, within a surface.
static __inline__ WKRPixelRect WKRPixelRectFromPoints(double x, double y, double width, double height, double scale,
	uint32_t pixelWidth, uint32_t pixelHeight)
{
	double s = WKRSurfaceScale(scale);
	double left, top, right, bottom;
	if (!(width > 0.0) || !(height > 0.0))
		return WKRPixelRectMake(0, 0, 0, 0);
	left = floor(x * s);
	top = floor(y * s);
	right = ceil((x + width) * s);
	bottom = ceil((y + height) * s);
	if (!(left > 0.0))
		left = 0.0;
	if (!(top > 0.0))
		top = 0.0;
	if (right > (double) pixelWidth)
		right = (double) pixelWidth;
	if (bottom > (double) pixelHeight)
		bottom = (double) pixelHeight;
	if (!(right > left) || !(bottom > top))
		return WKRPixelRectMake(0, 0, 0, 0);
	return WKRPixelRectMake((uint32_t) left, (uint32_t) top, (uint32_t) (right - left), (uint32_t) (bottom - top));
}

static __inline__ WKRPixelRect WKRPixelRectUnion(WKRPixelRect a, WKRPixelRect b)
{
	uint32_t x, y, right, bottom;
	if (WKRPixelRectIsEmpty(a))
		return b;
	if (WKRPixelRectIsEmpty(b))
		return a;
	x = a.x < b.x ? a.x : b.x;
	y = a.y < b.y ? a.y : b.y;
	right = a.x + a.width > b.x + b.width ? a.x + a.width : b.x + b.width;
	bottom = a.y + a.height > b.y + b.height ? a.y + a.height : b.y + b.height;
	return WKRPixelRectMake(x, y, right - x, bottom - y);
}

// Whether a surface described by the peer is consistent: two buffers of `distance` bytes apart in
// a region of `size` bytes, each large enough for the pixels.
static __inline__ int WKRSurfaceLayoutIsValid(uint32_t width, uint32_t height, uint32_t stride, uint64_t size, uint64_t distance)
{
	if (width == 0 || height == 0 || width > WKR_SURFACE_MAX_PIXELS || height > WKR_SURFACE_MAX_PIXELS)
		return 0;
	if (stride < width * 4u || stride > WKR_SURFACE_MAX_PIXELS * 4u)
		return 0;
	if (distance < (uint64_t) stride * height || distance > size / 2u)
		return 0;
	return 1;
}

#endif
