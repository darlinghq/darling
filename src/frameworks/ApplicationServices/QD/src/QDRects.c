/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// QuickDraw rectangles: shorts with the top-left corner inside and the
// bottom-right corner outside. A rectangle with bottom <= top or right <= left
// is empty. Rects are never normalized.
#include <QD/QD.h>
#include <math.h>

void SetRect(Rect *r, short left, short top, short right, short bottom) {
	r->top = top;
	r->left = left;
	r->bottom = bottom;
	r->right = right;
}

void OffsetRect(Rect *r, short dh, short dv) {
	r->left += dh;
	r->right += dh;
	r->top += dv;
	r->bottom += dv;
}

void InsetRect(Rect *r, short dh, short dv) {
	r->left += dh;
	r->right -= dh;
	r->top += dv;
	r->bottom -= dv;
}

Boolean EmptyRect(const Rect *r) {
	return r->bottom <= r->top || r->right <= r->left;
}

Boolean EqualRect(const Rect *rect1, const Rect *rect2) {
	return rect1->top == rect2->top && rect1->left == rect2->left &&
	       rect1->bottom == rect2->bottom && rect1->right == rect2->right;
}

Boolean PtInRect(Point pt, const Rect *r) {
	return pt.h >= r->left && pt.h < r->right && pt.v >= r->top && pt.v < r->bottom;
}

// The result is the all-zero rectangle, and the return value false, when the
// rectangles do not overlap.
Boolean SectRect(const Rect *src1, const Rect *src2, Rect *dstRect) {
	Rect result;
	result.top = src1->top > src2->top ? src1->top : src2->top;
	result.left = src1->left > src2->left ? src1->left : src2->left;
	result.bottom = src1->bottom < src2->bottom ? src1->bottom : src2->bottom;
	result.right = src1->right < src2->right ? src1->right : src2->right;
	if (EmptyRect(&result)) {
		SetRect(dstRect, 0, 0, 0, 0);
		return false;
	}
	*dstRect = result;
	return true;
}

// An empty source rectangle does not take part in the union; with both empty
// the result is the all-zero rectangle.
void UnionRect(const Rect *src1, const Rect *src2, Rect *dstRect) {
	Rect result;
	Boolean empty1 = EmptyRect(src1), empty2 = EmptyRect(src2);
	if (empty1 && empty2) {
		SetRect(dstRect, 0, 0, 0, 0);
		return;
	}
	if (empty1) {
		result = *src2;
	} else if (empty2) {
		result = *src1;
	} else {
		result.top = src1->top < src2->top ? src1->top : src2->top;
		result.left = src1->left < src2->left ? src1->left : src2->left;
		result.bottom = src1->bottom > src2->bottom ? src1->bottom : src2->bottom;
		result.right = src1->right > src2->right ? src1->right : src2->right;
	}
	*dstRect = result;
}

#ifndef __LP64__
void AddPt(Point src, Point *dst) {
	dst->h += src.h;
	dst->v += src.v;
}

void SubPt(Point src, Point *dst) {
	dst->h -= src.h;
	dst->v -= src.v;
}

// SetPt(pt, h, v): the point (h, v)
void SetPt(Point *pt, short h, short v) {
	pt->h = h;
	pt->v = v;
}

// PtToAngle: clockwise degrees from 12 o'clock. The point is measured in the rectangle's proportions, so a line through
// any top-right corner is 45 degrees even when the rectangle is not square (Inside Macintosh: Imaging With QuickDraw,
// "PtToAngle"). Doubling the coordinates represents the center of an odd-sized rectangle without truncating it.
void PtToAngle(const Rect *r, Point pt, short *angle) {
	double width, height, x, y, degrees;
	long rounded;

	if (!r || !angle)
		return;
	width = (double)r->right - r->left;
	height = (double)r->bottom - r->top;
	if (width == 0 || height == 0) {
		*angle = 0;
		return;
	}
	x = ((double)pt.h * 2 - r->left - r->right) / width;
	y = ((double)pt.v * 2 - r->top - r->bottom) / height;
	if (x == 0 && y == 0) {
		*angle = 0;
		return;
	}
	degrees = atan2(x, -y) * (180.0 / M_PI);
	if (degrees < 0)
		degrees += 360.0;
	rounded = lround(degrees) % 360;
	*angle = (short)rounded;
}

// DeltaPoint(ptA, ptB): the difference of two points as one long, the vertical
// difference ptA.v - ptB.v in the high-order word and the horizontal
// difference ptA.h - ptB.h in the low-order word. Each difference wraps within
// 16 bits, as the QuickDraw point arithmetic of AddPt and SubPt does.
long DeltaPoint(Point ptA, Point ptB) {
	unsigned short v = (unsigned short)(ptA.v - ptB.v);
	unsigned short h = (unsigned short)(ptA.h - ptB.h);
	return (long)(int)(((unsigned int)v << 16) | h);
}

// Angles of QuickDraw are in clockwise degrees from 12 o'clock, treated
// modulo 180, and a slope is the horizontal change over the vertical change
// along a line at that angle, where the vertical axis points down (so 12
// o'clock is the negative y direction): slope = -tan(angle).
Fixed SlopeFromAngle(short angle) {
	int a = angle % 180;
	double slope;
	if (a < 0)
		a += 180;
	if (a == 90)
		return 0x7FFFFFFF; // a horizontal line has no finite slope: the largest Fixed
	slope = -tan(a * (M_PI / 180.0)) * 65536.0;
	return (Fixed)lround(slope);
}

// QUIRK: AngleFromSlope answers with a whole number of degrees that is within 1 degree of the
// true angle, as the documentation of the call allows ("not necessarily within half a degree"), and the
// answer is not simply the nearest degree. On macOS 10.14.4 (i386, observed by calling the function for
// 900 slopes, tier 2: black-box observation, probe vd-upstream/mac-probes/classic2/slope2.py) the
// nearest-degree rule differs from it for 243 of the 900 slopes, and floor(angle * 1.006 + 0.5) for 13,
// each by one degree. A slope of 0 or above gives an angle from 90 to 180 (0 gives 180), a negative slope
// one from 0 to 90 (the slope of the opposite sign mirrors it: 180 minus).
// Test: tests/src/qd_toolbox_utilities.c, the cases marked quirk.
static short AngleOfMagnitude(double magnitude) {
	double degrees = atan(magnitude) * (180.0 / M_PI);
	short rounded = (short)floor(degrees * 1.006 + 0.5);
	return rounded > 90 ? 90 : rounded;
}

short AngleFromSlope(Fixed slope) {
	if (slope < 0)
		return AngleOfMagnitude(-(double)slope / 65536.0);
	return (short)(180 - AngleOfMagnitude((double)slope / 65536.0));
}
#endif
