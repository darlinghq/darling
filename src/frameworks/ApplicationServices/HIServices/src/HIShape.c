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

// HIShape holds an area of the plane as a set of rectangles, in coordinates
// whose y axis points down. The rectangles are kept in bands: rows of equal
// top and height, ordered from the top, with the rectangles of a row ordered
// from the left, apart from each other, and no two neighbouring rows with the
// same horizontal spans (they are one row then). An area has one such form,
// so two shapes are equal when their rectangles are.

#include <HIServices/HIShape.h>
#include <CoreFoundation/CFRuntime.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

struct __HIShape {
	CFRuntimeBase base;
	CFIndex count;
	CGRect *rects;
};

// A growable list of rectangles, for building a shape.
struct rect_list {
	CFIndex count, capacity;
	CGRect *rects;
};

static Boolean list_add(struct rect_list *list, CGRect r)
{
	if (list->count == list->capacity)
	{
		CFIndex capacity = list->capacity ? list->capacity * 2 : 8;
		CGRect *rects = realloc(list->rects, capacity * sizeof(CGRect));
		if (rects == NULL)
			return false;
		list->rects = rects;
		list->capacity = capacity;
	}
	list->rects[list->count++] = r;
	return true;
}

static void shapeFinalize(CFTypeRef cf)
{
	struct __HIShape *shape = (struct __HIShape *) cf;
	free(shape->rects);
	shape->rects = NULL;
	shape->count = 0;
}

static Boolean shapeEqual(CFTypeRef a, CFTypeRef b)
{
	const struct __HIShape *sa = a, *sb = b;
	if (sa->count != sb->count)
		return false;
	for (CFIndex i = 0; i < sa->count; i++)
		if (!CGRectEqualToRect(sa->rects[i], sb->rects[i]))
			return false;
	return true;
}

static CFHashCode shapeHash(CFTypeRef cf)
{
	const struct __HIShape *shape = cf;
	return (CFHashCode) shape->count;
}

static const CFRuntimeClass hiShapeClass = {
	0,
	"HIShape",
	NULL, // init
	NULL, // copy
	shapeFinalize,
	shapeEqual,
	shapeHash,
	NULL, // copyFormattingDesc
	NULL, // copyDebugDesc
};

static CFTypeID hiShapeTypeID;
static pthread_once_t hiShapeOnce = PTHREAD_ONCE_INIT;

static void registerShapeClass(void)
{
	hiShapeTypeID = _CFRuntimeRegisterClass(&hiShapeClass);
}

CFTypeID HIShapeGetTypeID(void)
{
	pthread_once(&hiShapeOnce, registerShapeClass);
	return hiShapeTypeID;
}

static struct __HIShape *createShape(void)
{
	struct __HIShape *shape = (struct __HIShape *) _CFRuntimeCreateInstance(kCFAllocatorDefault, HIShapeGetTypeID(),
		sizeof(struct __HIShape) - sizeof(CFRuntimeBase), NULL);
	if (shape != NULL)
	{
		shape->count = 0;
		shape->rects = NULL;
	}
	return shape;
}

// Gives the shape the rectangles of the list, which it takes over.
static void shapeTakeList(struct __HIShape *shape, struct rect_list *list)
{
	free(shape->rects);
	shape->rects = list->rects;
	shape->count = list->count;
	list->rects = NULL;
	list->count = list->capacity = 0;
}

static Boolean shapeSetRects(struct __HIShape *shape, const CGRect *rects, CFIndex count)
{
	CGRect *copy = NULL;
	if (count > 0)
	{
		copy = malloc(count * sizeof(CGRect));
		if (copy == NULL)
			return false;
		memcpy(copy, rects, count * sizeof(CGRect));
	}
	free(shape->rects);
	shape->rects = copy;
	shape->count = count;
	return true;
}

// A rectangle with positive width and height, or false for one that covers
// nothing.
static Boolean usableRect(const CGRect *in, CGRect *out)
{
	if (in == NULL || CGRectIsNull(*in) || CGRectIsInfinite(*in))
		return false;
	CGRect r = CGRectStandardize(*in);
	if (!(r.size.width > 0) || !(r.size.height > 0))
		return false;
	*out = r;
	return true;
}

// The rectangles of a shape that make up the band containing the rows from
// top to bottom (which lie within one band of it), as a range of indices.
static void bandSpans(HIShapeRef shape, CGFloat top, CGFloat bottom, CFIndex *first, CFIndex *end)
{
	*first = *end = 0;
	for (CFIndex i = 0; i < shape->count; i++)
	{
		const CGRect *r = &shape->rects[i];
		if (CGRectGetMinY(*r) <= top && CGRectGetMaxY(*r) >= bottom)
		{
			CFIndex j = i;
			while (j < shape->count && shape->rects[j].origin.y == r->origin.y)
				j++;
			*first = i;
			*end = j;
			return;
		}
		if (CGRectGetMinY(*r) >= bottom)
			return;
	}
}

static int compareFloats(const void *a, const void *b)
{
	CGFloat x = *(const CGFloat *) a, y = *(const CGFloat *) b;
	return x < y ? -1 : x > y ? 1 : 0;
}

// Sorts the values and drops repeated ones; returns how many are left.
static CFIndex sortUnique(CGFloat *values, CFIndex count)
{
	if (count == 0)
		return 0;
	qsort(values, count, sizeof(CGFloat), compareFloats);
	CFIndex n = 1;
	for (CFIndex i = 1; i < count; i++)
		if (values[i] != values[n - 1])
			values[n++] = values[i];
	return n;
}

enum shape_op { opUnion, opIntersect, opDifference, opXor };

static Boolean opKeeps(enum shape_op op, Boolean inA, Boolean inB)
{
	switch (op)
	{
		case opUnion: return inA || inB;
		case opIntersect: return inA && inB;
		case opDifference: return inA && !inB;
		case opXor: return inA != inB;
	}
	return false;
}

static Boolean spansCover(const CGRect *spans, CFIndex count, CGFloat x0, CGFloat x1)
{
	for (CFIndex i = 0; i < count; i++)
		if (CGRectGetMinX(spans[i]) <= x0 && CGRectGetMaxX(spans[i]) >= x1)
			return true;
	return false;
}

// Combines two shapes into a list of banded rectangles.
static Boolean combine(HIShapeRef a, HIShapeRef b, enum shape_op op, struct rect_list *out)
{
	CFIndex na = a ? a->count : 0, nb = b ? b->count : 0;
	out->count = 0;
	if (na + nb == 0)
		return true;

	CGFloat *ys = malloc(2 * (na + nb) * sizeof(CGFloat));
	CGFloat *xs = malloc(2 * (na + nb) * sizeof(CGFloat));
	if (ys == NULL || xs == NULL)
	{
		free(ys);
		free(xs);
		return false;
	}
	CFIndex ny = 0;
	for (CFIndex i = 0; i < na; i++)
	{
		ys[ny++] = CGRectGetMinY(a->rects[i]);
		ys[ny++] = CGRectGetMaxY(a->rects[i]);
	}
	for (CFIndex i = 0; i < nb; i++)
	{
		ys[ny++] = CGRectGetMinY(b->rects[i]);
		ys[ny++] = CGRectGetMaxY(b->rects[i]);
	}
	ny = sortUnique(ys, ny);

	Boolean ok = true;
	CFIndex previousBand = -1, previousCount = 0;
	for (CFIndex yi = 0; ok && yi + 1 < ny; yi++)
	{
		CGFloat top = ys[yi], bottom = ys[yi + 1];
		CFIndex fa = 0, ea = 0, fb = 0, eb = 0;
		if (a != NULL)
			bandSpans(a, top, bottom, &fa, &ea);
		if (b != NULL)
			bandSpans(b, top, bottom, &fb, &eb);

		CFIndex nx = 0;
		for (CFIndex i = fa; i < ea; i++)
		{
			xs[nx++] = CGRectGetMinX(a->rects[i]);
			xs[nx++] = CGRectGetMaxX(a->rects[i]);
		}
		for (CFIndex i = fb; i < eb; i++)
		{
			xs[nx++] = CGRectGetMinX(b->rects[i]);
			xs[nx++] = CGRectGetMaxX(b->rects[i]);
		}
		nx = sortUnique(xs, nx);

		CFIndex bandStart = out->count;
		for (CFIndex xi = 0; xi + 1 < nx; xi++)
		{
			CGFloat x0 = xs[xi], x1 = xs[xi + 1];
			Boolean inA = a != NULL && spansCover(a->rects + fa, ea - fa, x0, x1);
			Boolean inB = b != NULL && spansCover(b->rects + fb, eb - fb, x0, x1);
			if (!opKeeps(op, inA, inB))
				continue;
			if (out->count > bandStart && CGRectGetMaxX(out->rects[out->count - 1]) == x0)
				out->rects[out->count - 1].size.width = x1 - out->rects[out->count - 1].origin.x;
			else if (!list_add(out, CGRectMake(x0, top, x1 - x0, bottom - top)))
				ok = false;
		}
		CFIndex bandCount = out->count - bandStart;
		if (!ok || bandCount == 0)
			continue;

		// A row with the spans of the row just above it joins that row.
		if (previousBand >= 0 && previousCount == bandCount &&
			CGRectGetMaxY(out->rects[previousBand]) == top)
		{
			Boolean same = true;
			for (CFIndex i = 0; i < bandCount && same; i++)
			{
				const CGRect *p = &out->rects[previousBand + i], *c = &out->rects[bandStart + i];
				same = p->origin.x == c->origin.x && p->size.width == c->size.width;
			}
			if (same)
			{
				for (CFIndex i = 0; i < bandCount; i++)
					out->rects[previousBand + i].size.height = bottom - out->rects[previousBand + i].origin.y;
				out->count = bandStart;
				continue;
			}
		}
		previousBand = bandStart;
		previousCount = bandCount;
	}
	free(ys);
	free(xs);
	return ok;
}

static HIMutableShapeRef createCombined(HIShapeRef a, HIShapeRef b, enum shape_op op)
{
	if (a == NULL || b == NULL)
		return NULL;
	struct rect_list list = { 0 };
	if (!combine(a, b, op, &list))
	{
		free(list.rects);
		return NULL;
	}
	struct __HIShape *shape = createShape();
	if (shape != NULL)
		shapeTakeList(shape, &list);
	free(list.rects);
	return shape;
}

static OSStatus combineInto(HIShapeRef a, HIShapeRef b, enum shape_op op, HIMutableShapeRef result)
{
	if (a == NULL || b == NULL || result == NULL)
		return paramErr;
	struct rect_list list = { 0 };
	if (!combine(a, b, op, &list))
	{
		free(list.rects);
		return memFullErr;
	}
	// a or b may be the result itself; it changes only now.
	shapeTakeList(result, &list);
	free(list.rects);
	return noErr;
}

HIShapeRef HIShapeCreateEmpty(void)
{
	return createShape();
}

HIShapeRef HIShapeCreateWithRect(const CGRect *inRect)
{
	if (inRect == NULL)
		return NULL;
	struct __HIShape *shape = createShape();
	CGRect r;
	if (shape != NULL && usableRect(inRect, &r) && !shapeSetRects(shape, &r, 1))
	{
		CFRelease(shape);
		return NULL;
	}
	return shape;
}

HIShapeRef HIShapeCreateCopy(HIShapeRef inShape)
{
	return HIShapeCreateMutableCopy(inShape);
}

HIMutableShapeRef HIShapeCreateMutable(void)
{
	return createShape();
}

HIMutableShapeRef HIShapeCreateMutableCopy(HIShapeRef inOrig)
{
	if (inOrig == NULL)
		return NULL;
	struct __HIShape *shape = createShape();
	if (shape != NULL && !shapeSetRects(shape, inOrig->rects, inOrig->count))
	{
		CFRelease(shape);
		return NULL;
	}
	return shape;
}

HIMutableShapeRef HIShapeCreateMutableWithRect(const CGRect *inRect)
{
	return (HIMutableShapeRef) HIShapeCreateWithRect(inRect);
}

HIShapeRef HIShapeCreateIntersection(HIShapeRef inShape1, HIShapeRef inShape2)
{
	return createCombined(inShape1, inShape2, opIntersect);
}

HIShapeRef HIShapeCreateDifference(HIShapeRef inShape1, HIShapeRef inShape2)
{
	return createCombined(inShape1, inShape2, opDifference);
}

HIShapeRef HIShapeCreateUnion(HIShapeRef inShape1, HIShapeRef inShape2)
{
	return createCombined(inShape1, inShape2, opUnion);
}

HIShapeRef HIShapeCreateXor(HIShapeRef inShape1, HIShapeRef inShape2)
{
	return createCombined(inShape1, inShape2, opXor);
}

OSStatus HIShapeIntersect(HIShapeRef inShape1, HIShapeRef inShape2, HIMutableShapeRef outResult)
{
	return combineInto(inShape1, inShape2, opIntersect, outResult);
}

OSStatus HIShapeDifference(HIShapeRef inShape1, HIShapeRef inShape2, HIMutableShapeRef outResult)
{
	return combineInto(inShape1, inShape2, opDifference, outResult);
}

OSStatus HIShapeUnion(HIShapeRef inShape1, HIShapeRef inShape2, HIMutableShapeRef outResult)
{
	return combineInto(inShape1, inShape2, opUnion, outResult);
}

OSStatus HIShapeXor(HIShapeRef inShape1, HIShapeRef inShape2, HIMutableShapeRef outResult)
{
	return combineInto(inShape1, inShape2, opXor, outResult);
}

OSStatus HIShapeUnionWithRect(HIMutableShapeRef inShape, const CGRect *inRect)
{
	if (inShape == NULL || inRect == NULL)
		return paramErr;
	CGRect r;
	if (!usableRect(inRect, &r))
		return noErr;
	struct __HIShape rectShape = { .count = 1, .rects = &r };
	return combineInto(inShape, &rectShape, opUnion, inShape);
}

OSStatus HIShapeSetEmpty(HIMutableShapeRef inShape)
{
	if (inShape == NULL)
		return paramErr;
	shapeSetRects(inShape, NULL, 0);
	return noErr;
}

OSStatus HIShapeSetWithShape(HIMutableShapeRef inDestShape, HIShapeRef inSrcShape)
{
	if (inDestShape == NULL || inSrcShape == NULL)
		return paramErr;
	if (inDestShape == inSrcShape)
		return noErr;
	return shapeSetRects(inDestShape, inSrcShape->rects, inSrcShape->count) ? noErr : memFullErr;
}

OSStatus HIShapeOffset(HIMutableShapeRef inShape, CGFloat inDX, CGFloat inDY)
{
	if (inShape == NULL)
		return paramErr;
	for (CFIndex i = 0; i < inShape->count; i++)
	{
		inShape->rects[i].origin.x += inDX;
		inShape->rects[i].origin.y += inDY;
	}
	return noErr;
}

// Grows (amount > 0) the shape along one axis: the union of its rectangles,
// each made longer by amount at both ends.
static OSStatus growAxis(HIMutableShapeRef shape, CGFloat amount, Boolean horizontal)
{
	struct __HIShape *grown = createShape();
	if (grown == NULL)
		return memFullErr;
	OSStatus err = noErr;
	for (CFIndex i = 0; i < shape->count && err == noErr; i++)
	{
		CGRect r = horizontal ? CGRectInset(shape->rects[i], -amount, 0) : CGRectInset(shape->rects[i], 0, -amount);
		err = HIShapeUnionWithRect(grown, &r);
	}
	if (err == noErr)
		err = HIShapeSetWithShape(shape, grown);
	CFRelease(grown);
	return err;
}

// Shrinks the shape along one axis by amount (> 0) at every edge: what is
// left of it once everything outside it has grown by amount.
static OSStatus shrinkAxis(HIMutableShapeRef shape, CGFloat amount, Boolean horizontal)
{
	CGRect bounds;
	HIShapeGetBounds(shape, &bounds);
	CGRect frameRect = CGRectInset(bounds, -2 * amount - 1, -2 * amount - 1);
	struct __HIShape *outside = (struct __HIShape *) HIShapeCreateMutableWithRect(&frameRect);
	if (outside == NULL)
		return memFullErr;
	OSStatus err = HIShapeDifference(outside, shape, outside);
	if (err == noErr)
		err = growAxis(outside, amount, horizontal);
	if (err == noErr)
		err = HIShapeDifference(shape, outside, shape);
	CFRelease(outside);
	return err;
}

static OSStatus insetAxis(HIMutableShapeRef shape, CGFloat amount, Boolean horizontal)
{
	if (amount == 0 || shape->count == 0)
		return noErr;
	return amount > 0 ? shrinkAxis(shape, amount, horizontal) : growAxis(shape, -amount, horizontal);
}

OSStatus HIShapeInset(HIMutableShapeRef inShape, CGFloat inDX, CGFloat inDY)
{
	if (inShape == NULL)
		return paramErr;
	OSStatus err = insetAxis(inShape, inDX, true);
	if (err == noErr)
		err = insetAxis(inShape, inDY, false);
	return err;
}

Boolean HIShapeIsEmpty(HIShapeRef inShape)
{
	return inShape == NULL || inShape->count == 0;
}

Boolean HIShapeIsRectangular(HIShapeRef inShape)
{
	return inShape != NULL && inShape->count <= 1;
}

CGRect *HIShapeGetBounds(HIShapeRef inShape, CGRect *outRect)
{
	if (outRect == NULL)
		return NULL;
	if (inShape == NULL || inShape->count == 0)
	{
		*outRect = CGRectZero;
		return outRect;
	}
	CGRect bounds = inShape->rects[0];
	for (CFIndex i = 1; i < inShape->count; i++)
		bounds = CGRectUnion(bounds, inShape->rects[i]);
	*outRect = bounds;
	return outRect;
}

Boolean HIShapeContainsPoint(HIShapeRef inShape, const CGPoint *inPoint)
{
	if (inShape == NULL || inPoint == NULL)
		return false;
	for (CFIndex i = 0; i < inShape->count; i++)
		if (CGRectContainsPoint(inShape->rects[i], *inPoint))
			return true;
	return false;
}

Boolean HIShapeIntersectsRect(HIShapeRef inShape, const CGRect *inRect)
{
	CGRect r;
	if (inShape == NULL || !usableRect(inRect, &r))
		return false;
	for (CFIndex i = 0; i < inShape->count; i++)
		if (CGRectIntersectsRect(inShape->rects[i], r))
			return true;
	return false;
}

OSStatus HIShapeEnumerate(HIShapeRef inShape, OptionBits inOptions, HIShapeEnumerateProcPtr inProc, void *inRefcon)
{
	if (inShape == NULL || inProc == NULL)
		return paramErr;
	// The documentation gives the callback a rectangle only for
	// kHIShapeEnumerateRect; the other two messages get the bounds, so that a
	// callback that looks at the rectangle finds a valid one.
	CGRect bounds;
	HIShapeGetBounds(inShape, &bounds);
	OSStatus err = inProc(kHIShapeEnumerateInit, inShape, &bounds, inRefcon);
	if (err != noErr)
		return err;

	Boolean fromBottom = (inOptions & kHIShapeParseFromBottom) != 0;
	Boolean fromRight = (inOptions & kHIShapeParseFromRight) != 0;
	CFIndex count = inShape->count;
	CFIndex b = 0;
	// Walk the bands in the order asked for, then the rectangles of each.
	CFIndex *bandStarts = malloc((count + 1) * sizeof(CFIndex));
	if (bandStarts == NULL)
		err = memFullErr;
	CFIndex bands = 0;
	for (CFIndex i = 0; err == noErr && i < count; i++)
		if (i == 0 || inShape->rects[i].origin.y != inShape->rects[i - 1].origin.y)
			bandStarts[bands++] = i;
	if (err == noErr)
		bandStarts[bands] = count;
	for (b = 0; err == noErr && b < bands; b++)
	{
		CFIndex band = fromBottom ? bands - 1 - b : b;
		CFIndex first = bandStarts[band], end = bandStarts[band + 1];
		for (CFIndex k = 0; err == noErr && k < end - first; k++)
		{
			CGRect r = inShape->rects[fromRight ? end - 1 - k : first + k];
			err = inProc(kHIShapeEnumerateRect, inShape, &r, inRefcon);
		}
	}
	free(bandStarts);
	OSStatus terminated = inProc(kHIShapeEnumerateTerminate, inShape, &bounds, inRefcon);
	return err != noErr ? err : terminated;
}

OSStatus HIShapeReplacePathInCGContext(HIShapeRef inShape, CGContextRef inContext)
{
	if (inShape == NULL || inContext == NULL)
		return paramErr;
	CGContextBeginPath(inContext);
	for (CFIndex i = 0; i < inShape->count; i++)
		CGContextAddRect(inContext, inShape->rects[i]);
	return noErr;
}

// QuickDraw coordinates are whole numbers: each rectangle becomes the
// smallest QuickDraw rectangle around it.
OSStatus HIShapeGetAsQDRgn(HIShapeRef inShape, RgnHandle outRgn)
{
	if (inShape == NULL || outRgn == NULL)
		return paramErr;
	SetEmptyRgn(outRgn);
	if (inShape->count == 0)
		return noErr;
	RgnHandle piece = NewRgn();
	if (piece == NULL)
		return memFullErr;
	for (CFIndex i = 0; i < inShape->count; i++)
	{
		const CGRect *r = &inShape->rects[i];
		Rect qr;
		qr.left = (short) floor(CGRectGetMinX(*r));
		qr.top = (short) floor(CGRectGetMinY(*r));
		qr.right = (short) ceil(CGRectGetMaxX(*r));
		qr.bottom = (short) ceil(CGRectGetMaxY(*r));
		RectRgn(piece, &qr);
		UnionRgn(outRgn, piece, outRgn);
	}
	DisposeRgn(piece);
	return noErr;
}
