/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include "PKPlatformSupport.h"

BOOL PKGetColorComponents(_PKColor *color, CGFloat rgba[4])
{
	NSColor *rgb = [color colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
	if (!rgb)
		return NO;
	rgba[0] = rgb.redComponent;
	rgba[1] = rgb.greenComponent;
	rgba[2] = rgb.blueComponent;
	rgba[3] = rgb.alphaComponent;
	return YES;
}

/* Whether macOS settles the appearance of a system color here is not measured for AppKit. */
_PKColor *PKColorForInk(_PKColor *color)
{
	return color;
}

_PKColor *PKColorWithComponents(const CGFloat rgba[4])
{
	return [NSColor colorWithColorSpace:[NSColorSpace sRGBColorSpace] components:rgba count:4];
}

BOOL PKEnumeratePath(_PKBezierPath *path, NSUInteger limit, void (NS_NOESCAPE ^block)(PKElement, const CGPoint *))
{
	const NSInteger count = path.elementCount;
	if ((NSUInteger)count > limit)
		return NO;
	for (NSInteger i = 0; i < count; ++i) {
		NSPoint points[3];
		switch ([path elementAtIndex:i associatedPoints:points]) {
		case NSMoveToBezierPathElement:
			block(PK_ELEMENT_MOVE, points);
			break;
		case NSLineToBezierPathElement:
			block(PK_ELEMENT_LINE, points);
			break;
		case NSCurveToBezierPathElement:
			block(PK_ELEMENT_CURVE, points);
			break;
		case NSClosePathBezierPathElement:
			block(PK_ELEMENT_CLOSE, points);
			break;
		default:
			break;
		}
	}
	return YES;
}

void PKAppendElement(_PKBezierPath *path, PKElement element, const CGPoint *points)
{
	switch (element) {
	case PK_ELEMENT_MOVE:
		[path moveToPoint:points[0]];
		break;
	case PK_ELEMENT_LINE:
		[path lineToPoint:points[0]];
		break;
	case PK_ELEMENT_CURVE:
		[path curveToPoint:points[2] controlPoint1:points[0] controlPoint2:points[1]];
		break;
	case PK_ELEMENT_CLOSE:
		[path closePath];
		break;
	}
}

BOOL PKPathUsesEvenOddRule(_PKBezierPath *path)
{
	return path.windingRule == NSEvenOddWindingRule;
}

void PKPathSetEvenOddRule(_PKBezierPath *path, BOOL evenOdd)
{
	path.windingRule = evenOdd ? NSEvenOddWindingRule : NSNonZeroWindingRule;
}
