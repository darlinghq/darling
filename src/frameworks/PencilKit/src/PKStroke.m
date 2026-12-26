/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <PencilKit/PKStroke.h>
#include "PKSpline.h"

static PKTip tip_of_ink(PKInkType type)
{
	if ([type isEqualToString:PKInkTypePencil] || [type isEqualToString:PKInkTypeWatercolor])
		return PK_TIP_SOFT;
	if ([type isEqualToString:PKInkTypeMarker])
		return PK_TIP_MARKER;
	if ([type isEqualToString:PKInkTypeFountainPen])
		return PK_TIP_FOUNTAIN_PEN;
	if ([type isEqualToString:PKInkTypeCrayon])
		return PK_TIP_CRAYON;
	if ([type isEqualToString:PKInkTypeReed])
		return PK_TIP_REED;
	return PK_TIP_PEN;
}

@implementation PKStroke

- (instancetype)initWithInk:(PKInk *)ink strokePath:(PKStrokePath *)strokePath transform:(CGAffineTransform)transform mask:(NSBezierPath *)mask
{
	if ((self = [super init])) {
		_ink = ink;
		_path = strokePath;
		_transform = transform;
		_mask = [mask copy];
	}
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	return self;
}

/*
 * The area that the tip of the ink covers along the curve, in whole numbers.
 *
 * QUIRK: with a mask it is the box of the mask, moved by the transform, although the transform does not move the mask
 * itself (see maskedPathRanges). Evidence: black-box observation with the public API on macOS 26.7.3 (tier 2). Test:
 * tests/src/pencilkit_drawing.swift.
 */
- (CGRect)renderBounds
{
	if (_mask)
		return CGRectIntegral(CGRectApplyAffineTransform(NSRectToCGRect(_mask.bounds), _transform));
	PKTip tip = tip_of_ink(_ink.inkType);
	__block CGRect bounds = CGRectNull;
	PKFloatRange *all = [[PKFloatRange alloc] initWithLowerBound:0 upperBound:_path.count];
	[_path enumerateInterpolatedPointsInRange:all strideByParametricStep:0.125 usingBlock:^(PKStrokePoint *point, BOOL *stop) {
		double x, y;
		PKTipReach(tip, point.size.width, point.size.height, point.azimuth, &x, &y);
		bounds = CGRectUnion(bounds, CGRectMake(point.location.x - x, point.location.y - y, 2 * x, 2 * y));
	}];
	return CGRectIsNull(bounds) ? bounds : CGRectIntegral(CGRectApplyAffineTransform(bounds, _transform));
}

- (NSArray<PKFloatRange *> *)maskedPathRanges
{
	if (_path.count == 0)
		return @[];
	if (!_mask)
		return @[ [[PKFloatRange alloc] initWithLowerBound:0 upperBound:_path.count - 1] ];

	/* The runs of sampled values whose place is inside the mask. */
	NSMutableArray<PKFloatRange *> *ranges = [NSMutableArray array];
	const NSUInteger steps = 32, last = (_path.count - 1) * steps;
	NSInteger start = -1;
	for (NSUInteger i = 0; i <= last; ++i) {
		CGPoint place = CGPointApplyAffineTransform([_path interpolatedLocationAt:(CGFloat)i / steps], _transform);
		BOOL inside = [_mask containsPoint:NSPointFromCGPoint(place)];
		if (inside && start < 0)
			start = i;
		if (start >= 0 && (!inside || i == last)) {
			[ranges addObject:[[PKFloatRange alloc] initWithLowerBound:(CGFloat)start / steps upperBound:(CGFloat)(inside ? i : i - 1) / steps]];
			start = -1;
		}
	}
	return ranges;
}

@end
