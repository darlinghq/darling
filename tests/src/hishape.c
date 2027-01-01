/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// HIShape: rectangular shapes created from a rectangle, an empty shape and
// copies, with the bounds, point and rectangle queries; shapes of several
// rectangles made with union, intersection, difference and xor, in place and
// into new shapes; offset, inset, enumeration and conversion to a QuickDraw
// region and a CGContext path.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

static int g_failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void test_hishape(void)
{
	CGRect r = CGRectMake(1, 2, 30, 40);
	HIShapeRef shape = HIShapeCreateWithRect(&r);
	CHECK(shape != NULL);
	if (shape == NULL)
		return;
	CHECK(CFGetTypeID(shape) == HIShapeGetTypeID());
	CGRect b;
	CHECK(HIShapeGetBounds(shape, &b) == &b && CGRectEqualToRect(b, r));
	CHECK(HIShapeIsRectangular(shape) && !HIShapeIsEmpty(shape));
	CGPoint in = CGPointMake(5, 5), out = CGPointMake(100, 5);
	CHECK(HIShapeContainsPoint(shape, &in) && !HIShapeContainsPoint(shape, &out));
	CGRect overlap = CGRectMake(20, 20, 100, 100), apart = CGRectMake(200, 200, 5, 5);
	CHECK(HIShapeIntersectsRect(shape, &overlap) && !HIShapeIntersectsRect(shape, &apart));
	HIShapeRef copy = HIShapeCreateCopy(shape);
	CHECK(copy != NULL && copy != shape);
	if (copy != NULL)
	{
		CHECK(HIShapeGetBounds(copy, &b) != NULL && CGRectEqualToRect(b, r));
		CFRelease(copy);
	}
	CFRelease(shape);

	HIShapeRef empty = HIShapeCreateEmpty();
	CHECK(empty != NULL && HIShapeIsEmpty(empty));
	if (empty != NULL)
	{
		CHECK(!HIShapeContainsPoint(empty, &in));
		CFRelease(empty);
	}
	CHECK(HIShapeCreateWithRect(NULL) == NULL);
	CHECK(HIShapeCreateCopy(NULL) == NULL);
}

static int g_rects;
static CGRect g_seen[16];
static int g_messages[20];
static int g_message_count;

static OSStatus collect(int message, HIShapeRef shape, const CGRect *rect, void *refcon)
{
	(void) shape;
	(void) refcon;
	if (g_message_count < 20)
		g_messages[g_message_count++] = message;
	if (message == kHIShapeEnumerateRect && rect != NULL && g_rects < 16)
		g_seen[g_rects++] = *rect;
	return noErr;
}

static OSStatus stop_after_first(int message, HIShapeRef shape, const CGRect *rect, void *refcon)
{
	(void) shape;
	(void) rect;
	int *count = refcon;
	if (message == kHIShapeEnumerateRect && ++*count == 1)
		return 1234;
	return noErr;
}

// The rectangles of a shape, from the top left.
static int shape_rects(HIShapeRef shape, OptionBits options)
{
	g_rects = 0;
	g_message_count = 0;
	if (HIShapeEnumerate(shape, options, collect, NULL) != noErr)
		return -1;
	return g_rects;
}

static Boolean has_point(HIShapeRef shape, CGFloat x, CGFloat y)
{
	CGPoint p = CGPointMake(x, y);
	return HIShapeContainsPoint(shape, &p);
}

static void test_operations(void)
{
	CGRect ra = CGRectMake(0, 0, 10, 10), rb = CGRectMake(5, 5, 10, 10);
	HIShapeRef a = HIShapeCreateWithRect(&ra), b = HIShapeCreateWithRect(&rb);
	CHECK(a != NULL && b != NULL);
	if (a == NULL || b == NULL)
		return;
	CGRect bounds;

	// union of two overlapping squares: three bands
	HIShapeRef u = HIShapeCreateUnion(a, b);
	CHECK(u != NULL && !HIShapeIsEmpty(u) && !HIShapeIsRectangular(u));
	CHECK(HIShapeGetBounds(u, &bounds) != NULL && CGRectEqualToRect(bounds, CGRectMake(0, 0, 15, 15)));
	CHECK(has_point(u, 1, 1) && has_point(u, 14, 14) && !has_point(u, 14, 1) && !has_point(u, 1, 14));
	CHECK(shape_rects(u, kHIShapeParseFromTopLeft) == 3);
	CHECK(CGRectEqualToRect(g_seen[0], CGRectMake(0, 0, 10, 5)));
	CHECK(CGRectEqualToRect(g_seen[1], CGRectMake(0, 5, 15, 5)));
	CHECK(CGRectEqualToRect(g_seen[2], CGRectMake(5, 10, 10, 5)));
	CHECK(g_message_count == 5 && g_messages[0] == kHIShapeEnumerateInit &&
		g_messages[4] == kHIShapeEnumerateTerminate);
	CHECK(shape_rects(u, kHIShapeParseFromBottomRight) == 3 && CGRectEqualToRect(g_seen[0], CGRectMake(5, 10, 10, 5)));

	// intersection and difference
	HIShapeRef i = HIShapeCreateIntersection(a, b);
	CHECK(i != NULL && HIShapeIsRectangular(i));
	CHECK(HIShapeGetBounds(i, &bounds) != NULL && CGRectEqualToRect(bounds, CGRectMake(5, 5, 5, 5)));
	HIShapeRef d = HIShapeCreateDifference(a, b);
	CHECK(d != NULL && shape_rects(d, kHIShapeParseFromTopLeft) == 2);
	CHECK(CGRectEqualToRect(g_seen[0], CGRectMake(0, 0, 10, 5)) && CGRectEqualToRect(g_seen[1], CGRectMake(0, 5, 5, 5)));
	CHECK(has_point(d, 1, 6) && !has_point(d, 6, 6));
	HIShapeRef x = HIShapeCreateXor(a, b);
	CHECK(x != NULL && shape_rects(x, kHIShapeParseFromTopLeft) == 4);
	CHECK(!has_point(x, 6, 6) && has_point(x, 1, 1) && has_point(x, 12, 12));

	// shapes apart intersect in nothing
	CGRect rc = CGRectMake(100, 100, 5, 5);
	HIShapeRef c = HIShapeCreateWithRect(&rc);
	HIShapeRef none = HIShapeCreateIntersection(a, c);
	CHECK(none != NULL && HIShapeIsEmpty(none));
	CHECK(HIShapeGetBounds(none, &bounds) != NULL && CGRectIsEmpty(bounds));

	// in place, with the result one of the operands (as a region class does)
	HIMutableShapeRef m = HIShapeCreateMutable();
	CHECK(m != NULL && HIShapeIsEmpty(m));
	CGRect big = CGRectMake(-221, -86, 800, 622), client = CGRectMake(0, 0, 564, 521);
	CHECK(HIShapeUnionWithRect(m, &big) == noErr);
	HIShapeRef clientShape = HIShapeCreateWithRect(&client);
	CHECK(HIShapeIntersect(m, clientShape, m) == noErr);
	CHECK(!HIShapeIsEmpty(m) && HIShapeGetBounds(m, &bounds) != NULL && CGRectEqualToRect(bounds, client));
	CHECK(HIShapeOffset(m, 10, -20) == noErr);
	CHECK(HIShapeGetBounds(m, &bounds) != NULL && CGRectEqualToRect(bounds, CGRectMake(10, -20, 564, 521)));
	CGRect rfar = CGRectMake(1000, 1000, 5, 5);
	HIShapeRef far = HIShapeCreateWithRect(&rfar);
	CHECK(HIShapeUnion(m, far, m) == noErr && !HIShapeIsRectangular(m));
	CHECK(HIShapeDifference(m, far, m) == noErr && HIShapeIsRectangular(m));
	CHECK(HIShapeDifference(m, c, m) == noErr && !HIShapeIsRectangular(m) && !has_point(m, 101, 101) && has_point(m, 99, 101));
	CFRelease(far);
	CHECK(HIShapeXor(m, m, m) == noErr && HIShapeIsEmpty(m));
	CHECK(HIShapeSetWithShape(m, u) == noErr && CFEqual(m, u));
	CHECK(HIShapeSetEmpty(m) == noErr && HIShapeIsEmpty(m));

	// two rectangles side by side make one
	CGRect left = CGRectMake(0, 0, 5, 5), right = CGRectMake(5, 0, 5, 5);
	CHECK(HIShapeUnionWithRect(m, &left) == noErr && HIShapeUnionWithRect(m, &right) == noErr);
	CHECK(HIShapeIsRectangular(m) && HIShapeGetBounds(m, &bounds) != NULL && CGRectEqualToRect(bounds, CGRectMake(0, 0, 10, 5)));
	HIMutableShapeRef copy = HIShapeCreateMutableCopy(m);
	CHECK(copy != NULL && copy != m && CFEqual(copy, m));

	// inset: a rectangle shrinks and grows; a shape of two bands shrinks in
	// each band and between them
	CHECK(HIShapeInset(copy, 1, 2) == noErr);
	CHECK(HIShapeGetBounds(copy, &bounds) != NULL && CGRectEqualToRect(bounds, CGRectMake(1, 2, 8, 1)));
	CHECK(HIShapeInset(copy, -1, -2) == noErr && CFEqual(copy, m));
	CHECK(HIShapeInset(copy, 5, 0) == noErr && HIShapeIsEmpty(copy));
	HIMutableShapeRef ushrink = HIShapeCreateMutableCopy(u);
	CHECK(ushrink != NULL && HIShapeInset(ushrink, 1, 1) == noErr);
	CHECK(has_point(ushrink, 1, 1) && !has_point(ushrink, 0.5, 0.5) && has_point(ushrink, 13.5, 13.5) &&
		!has_point(ushrink, 14.5, 14.5) && !has_point(ushrink, 9.5, 1));

	// mutable shape made from a rectangle
	HIMutableShapeRef mr = HIShapeCreateMutableWithRect(&ra);
	CHECK(mr != NULL && CFEqual(mr, a));
	CHECK(HIShapeUnion(mr, b, mr) == noErr && CFEqual(mr, u));

	// stopping an enumeration returns the callback's result
	int count = 0;
	CHECK(HIShapeEnumerate(u, kHIShapeParseFromTopLeft, stop_after_first, &count) == 1234 && count == 1);

	// QuickDraw region of a shape
	RgnHandle rgn = NewRgn();
	CHECK(HIShapeGetAsQDRgn(u, rgn) == noErr);
	Rect rb2;
	GetRegionBounds(rgn, &rb2);
	CHECK(rb2.left == 0 && rb2.top == 0 && rb2.right == 15 && rb2.bottom == 15);
	Point inside = { 12, 12 }, outside = { 2, 12 }; // v, h
	CHECK(PtInRgn(inside, rgn) && !PtInRgn(outside, rgn));
	DisposeRgn(rgn);

	// path of a shape in a context: the context's path bounds are the shape's
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef ctx = CGBitmapContextCreate(NULL, 32, 32, 8, 32 * 4, space, (CGBitmapInfo) kCGImageAlphaPremultipliedLast);
	CHECK(ctx != NULL);
	if (ctx != NULL)
	{
		CHECK(HIShapeReplacePathInCGContext(u, ctx) == noErr);
		CHECK(CGRectEqualToRect(CGContextGetPathBoundingBox(ctx), CGRectMake(0, 0, 15, 15)));
		CGContextRelease(ctx);
	}
	CGColorSpaceRelease(space);

	// missing arguments
	CHECK(HIShapeCreateUnion(a, NULL) == NULL);
	CHECK(HIShapeIntersect(a, b, NULL) == paramErr);
	CHECK(HIShapeOffset(NULL, 1, 1) == paramErr);
	CHECK(HIShapeEnumerate(a, 0, NULL, NULL) == paramErr);

	CFRelease(mr);
	CFRelease(ushrink);
	CFRelease(copy);
	CFRelease(m);
	CFRelease(clientShape);
	CFRelease(none);
	CFRelease(c);
	CFRelease(x);
	CFRelease(d);
	CFRelease(i);
	CFRelease(u);
	CFRelease(b);
	CFRelease(a);
}

int main(void)
{
	test_hishape();
	test_operations();
	if (g_failures != 0)
	{
		printf("hishape: %d failure(s)\n", g_failures);
		return 1;
	}
	printf("PASS hishape\n");
	return 0;
}
