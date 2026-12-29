/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesSupport/NotesSupport.h>
#include <math.h>

static CGRect rectMake(CGFloat x, CGFloat y, CGFloat width, CGFloat height)
{
	return (CGRect){{x, y}, {width, height}};
}

CGFloat TSUClamp(CGFloat value, CGFloat minimum, CGFloat maximum)
{
	return fmin(fmax(value, minimum), maximum);
}

CGPoint TSDAddPoints(CGPoint a, CGPoint b)
{
	return (CGPoint){a.x + b.x, a.y + b.y};
}

CGPoint TSDSubtractPoints(CGPoint a, CGPoint b)
{
	return (CGPoint){a.x - b.x, a.y - b.y};
}

CGFloat TSDDistance(CGPoint a, CGPoint b)
{
	return hypot(a.x - b.x, a.y - b.y);
}

CGPoint TSDClampPointInRect(CGPoint point, CGRect rect)
{
	return (CGPoint){TSUClamp(point.x, rect.origin.x, rect.origin.x + rect.size.width),
	    TSUClamp(point.y, rect.origin.y, rect.origin.y + rect.size.height)};
}

CGFloat TSDDistanceToRect(CGPoint point, CGRect rect)
{
	return TSDDistance(point, TSDClampPointInRect(point, rect));
}

CGPoint TSDCenterOfRect(CGRect rect)
{
	return (CGPoint){rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2};
}

BOOL TSDPointInRectInclusive(CGPoint point, CGRect rect)
{
	CGPoint clamped = TSDClampPointInRect(point, rect);
	return clamped.x == point.x && clamped.y == point.y;
}

CGRect TSDClampRectToRect(CGRect rect, CGRect bounds)
{
	CGFloat width = fmin(rect.size.width, bounds.size.width);
	CGFloat height = fmin(rect.size.height, bounds.size.height);
	return rectMake(TSUClamp(rect.origin.x, bounds.origin.x, bounds.origin.x + bounds.size.width - width),
	    TSUClamp(rect.origin.y, bounds.origin.y, bounds.origin.y + bounds.size.height - height), width, height);
}

CGPoint TSDNormalizedPointInRect(CGPoint point, CGRect rect)
{
	return (CGPoint){rect.size.width ? (point.x - rect.origin.x) / rect.size.width : 0,
	    rect.size.height ? (point.y - rect.origin.y) / rect.size.height : 0};
}

CGRect TSDNormalizedSubrectInRect(CGRect subrect, CGRect rect)
{
	CGPoint origin = TSDNormalizedPointInRect(subrect.origin, rect);
	return rectMake(origin.x, origin.y, rect.size.width ? subrect.size.width / rect.size.width : 0,
	    rect.size.height ? subrect.size.height / rect.size.height : 0);
}

const CGRect TSDRectUnit = {{0, 0}, {1, 1}};

CGRect TSDRectWithCenterAndSize(CGPoint center, CGSize size)
{
	return rectMake(center.x - size.width / 2, center.y - size.height / 2, size.width, size.height);
}

CGRect TSDRectWithTopLeftPoint(CGPoint point, CGSize size)
{
	return rectMake(point.x, point.y, size.width, size.height);
}

CGRect TSDRectWithTopRightPoint(CGPoint point, CGSize size)
{
	return rectMake(point.x - size.width, point.y, size.width, size.height);
}

CGSize TSDRoundedSize(CGSize size)
{
	return (CGSize){round(size.width), round(size.height)};
}
