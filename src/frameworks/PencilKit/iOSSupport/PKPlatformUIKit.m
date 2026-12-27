/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include "PKPlatformSupport.h"

BOOL PKGetColorComponents(_PKColor *color, CGFloat rgba[4])
{
	/* A pattern has no components, but UIColor does not say so. */
	CGColorSpaceRef space = CGColorGetColorSpace(color.CGColor);
	if (!space || CGColorSpaceGetModel(space) == kCGColorSpaceModelPattern)
		return NO;
	return [color getRed:&rgba[0] green:&rgba[1] blue:&rgba[2] alpha:&rgba[3]];
}

/*
 * QUIRK: an ink keeps the color that a system color has in the light or dark style that is current when the ink is made. A
 * later change of the style does not matter. Evidence: black-box observation with the public API on macOS 26.7.3 (tier 2).
 * Test: tests/src/pencilkit_drawing.swift.
 */
_PKColor *PKColorForInk(_PKColor *color)
{
	return [color resolvedColorWithTraitCollection:[UITraitCollection currentTraitCollection]];
}

_PKColor *PKColorWithComponents(const CGFloat rgba[4])
{
	return [UIColor colorWithRed:rgba[0] green:rgba[1] blue:rgba[2] alpha:rgba[3]];
}

typedef struct {
	NSUInteger count;
	CGPoint start, last;
	void (^__unsafe_unretained block)(PKElement, const CGPoint *);
} PKPathWalk;

static void count_element(void *info, const CGPathElement *element)
{
	++((PKPathWalk *)info)->count;
}

static void visit_element(void *info, const CGPathElement *element)
{
	PKPathWalk *walk = info;
	const CGPoint *p = element->points;
	switch (element->type) {
	case kCGPathElementMoveToPoint:
		walk->start = walk->last = p[0];
		walk->block(PK_ELEMENT_MOVE, p);
		break;
	case kCGPathElementAddLineToPoint:
		walk->last = p[0];
		walk->block(PK_ELEMENT_LINE, p);
		break;
	case kCGPathElementAddQuadCurveToPoint: {
		/* The same curve with two control points. */
		CGPoint from = walk->last;
		CGPoint cubic[3] = { { (from.x + 2 * p[0].x) / 3, (from.y + 2 * p[0].y) / 3 },
				     { (p[1].x + 2 * p[0].x) / 3, (p[1].y + 2 * p[0].y) / 3 }, p[1] };
		walk->last = p[1];
		walk->block(PK_ELEMENT_CURVE, cubic);
		break;
	}
	case kCGPathElementAddCurveToPoint:
		walk->last = p[2];
		walk->block(PK_ELEMENT_CURVE, p);
		break;
	case kCGPathElementCloseSubpath:
		walk->last = walk->start;
		walk->block(PK_ELEMENT_CLOSE, p);
		break;
	}
}

BOOL PKEnumeratePath(_PKBezierPath *path, NSUInteger limit, void (NS_NOESCAPE ^block)(PKElement, const CGPoint *))
{
	PKPathWalk walk = { .block = block };
	CGPathRef elements = path.CGPath;
	if (!elements)
		return YES;
	CGPathApply(elements, &walk, count_element);
	if (walk.count > limit)
		return NO;
	CGPathApply(elements, &walk, visit_element);
	return YES;
}

void PKAppendElement(_PKBezierPath *path, PKElement element, const CGPoint *points)
{
	switch (element) {
	case PK_ELEMENT_MOVE:
		[path moveToPoint:points[0]];
		break;
	case PK_ELEMENT_LINE:
		[path addLineToPoint:points[0]];
		break;
	case PK_ELEMENT_CURVE:
		[path addCurveToPoint:points[2] controlPoint1:points[0] controlPoint2:points[1]];
		break;
	case PK_ELEMENT_CLOSE:
		[path closePath];
		break;
	}
}

BOOL PKPathUsesEvenOddRule(_PKBezierPath *path)
{
	return path.usesEvenOddFillRule;
}

void PKPathSetEvenOddRule(_PKBezierPath *path, BOOL evenOdd)
{
	path.usesEvenOddFillRule = evenOdd;
}
