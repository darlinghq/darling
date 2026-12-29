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
/* UIBezierPath is a CGPath with its stroking and filling parameters; all of the
 * geometry and drawing is CoreGraphics'. */
#import <UIKit/UIBezierPath.h>
#import <UIKit/UIGraphicsContext.h>
#include <math.h>

struct reverseElement {
	CGPathElementType type;
	CGPoint points[3];
};

static void collectElements(void *info, const CGPathElement *element)
{
	static const int counts[] = { 1, 1, 2, 3, 0 };
	struct reverseElement copy = { element->type };
	for (int i = 0; i < counts[element->type]; i++)
		copy.points[i] = element->points[i];
	[(__bridge NSMutableData *)info appendBytes:&copy length:sizeof(copy)];
}

@implementation UIBezierPath {
	CGMutablePathRef _path;
	CGFloat _lineWidth, _miterLimit, _flatness, _dashPhase;
	CGLineCap _lineCap;
	CGLineJoin _lineJoin;
	NSData *_dashes;
	BOOL _evenOdd;
}

- (instancetype)init
{
	if ((self = [super init])) {
		_path = CGPathCreateMutable();
		_lineWidth = 1;
		_miterLimit = 10;
		_flatness = 0.6;
		_lineCap = kCGLineCapButt;
		_lineJoin = kCGLineJoinMiter;
	}
	return self;
}

- (void)dealloc
{
	CGPathRelease(_path);
}

+ (instancetype)bezierPath
{
	return [[self alloc] init];
}

+ (instancetype)bezierPathWithCGPath:(CGPathRef)path
{
	UIBezierPath *bezier = [[self alloc] init];
	[bezier setCGPath:path];
	return bezier;
}

+ (instancetype)bezierPathWithRect:(CGRect)rect
{
	UIBezierPath *bezier = [[self alloc] init];
	CGPathAddRect(bezier->_path, NULL, rect);
	return bezier;
}

+ (instancetype)bezierPathWithOvalInRect:(CGRect)rect
{
	UIBezierPath *bezier = [[self alloc] init];
	CGPathAddEllipseInRect(bezier->_path, NULL, rect);
	return bezier;
}

/* One rounded rectangle, the chosen corners rounded by quarter ellipses. */
static void addRoundedRect(CGMutablePathRef path, CGRect r, UIRectCorner corners, CGSize radii)
{
	r = CGRectStandardize(r);
	CGFloat rx = MAX(0, MIN(radii.width, r.size.width / 2));
	CGFloat ry = MAX(0, MIN(radii.height, r.size.height / 2));
	if (rx == 0 || ry == 0) {
		CGPathAddRect(path, NULL, r);
		return;
	}
	const CGFloat k = 0.5522847498307936;    /* cubic approximation of a quarter circle */
	CGFloat left = CGRectGetMinX(r), right = CGRectGetMaxX(r), top = CGRectGetMinY(r), bottom = CGRectGetMaxY(r);
	BOOL tl = (corners & UIRectCornerTopLeft) != 0, tr = (corners & UIRectCornerTopRight) != 0;
	BOOL bl = (corners & UIRectCornerBottomLeft) != 0, br = (corners & UIRectCornerBottomRight) != 0;
	CGPathMoveToPoint(path, NULL, left + (tl ? rx : 0), top);
	CGPathAddLineToPoint(path, NULL, right - (tr ? rx : 0), top);
	if (tr)
		CGPathAddCurveToPoint(path, NULL, right - rx + rx * k, top, right, top + ry - ry * k, right, top + ry);
	CGPathAddLineToPoint(path, NULL, right, bottom - (br ? ry : 0));
	if (br)
		CGPathAddCurveToPoint(path, NULL, right, bottom - ry + ry * k, right - rx + rx * k, bottom, right - rx, bottom);
	CGPathAddLineToPoint(path, NULL, left + (bl ? rx : 0), bottom);
	if (bl)
		CGPathAddCurveToPoint(path, NULL, left + rx - rx * k, bottom, left, bottom - ry + ry * k, left, bottom - ry);
	CGPathAddLineToPoint(path, NULL, left, top + (tl ? ry : 0));
	if (tl)
		CGPathAddCurveToPoint(path, NULL, left, top + ry - ry * k, left + rx - rx * k, top, left + rx, top);
	CGPathCloseSubpath(path);
}

+ (instancetype)bezierPathWithRoundedRect:(CGRect)rect cornerRadius:(CGFloat)radius
{
	UIBezierPath *bezier = [[self alloc] init];
	addRoundedRect(bezier->_path, rect, UIRectCornerAllCorners, CGSizeMake(radius, radius));
	return bezier;
}

+ (instancetype)bezierPathWithRoundedRect:(CGRect)rect byRoundingCorners:(UIRectCorner)corners cornerRadii:(CGSize)radii
{
	UIBezierPath *bezier = [[self alloc] init];
	addRoundedRect(bezier->_path, rect, corners, radii);
	return bezier;
}

+ (instancetype)bezierPathWithArcCenter:(CGPoint)center radius:(CGFloat)radius startAngle:(CGFloat)start
                               endAngle:(CGFloat)end clockwise:(BOOL)clockwise
{
	UIBezierPath *bezier = [[self alloc] init];
	[bezier addArcWithCenter:center radius:radius startAngle:start endAngle:end clockwise:clockwise];
	return bezier;
}

- (CGPathRef)CGPath
{
	return (CGPathRef)CFAutorelease(CGPathCreateCopy(_path));
}

- (void)setCGPath:(CGPathRef)path
{
	CGMutablePathRef copy = path != NULL ? CGPathCreateMutableCopy(path) : CGPathCreateMutable();
	CGPathRelease(_path);
	_path = copy;
}

- (id)copyWithZone:(NSZone *)zone
{
	UIBezierPath *copy = [[[self class] alloc] init];
	[copy setCGPath:_path];
	copy->_lineWidth = _lineWidth;
	copy->_miterLimit = _miterLimit;
	copy->_flatness = _flatness;
	copy->_lineCap = _lineCap;
	copy->_lineJoin = _lineJoin;
	copy->_dashes = _dashes;
	copy->_dashPhase = _dashPhase;
	copy->_evenOdd = _evenOdd;
	return copy;
}

+ (BOOL)supportsSecureCoding { return YES; }

- (void)encodeWithCoder:(NSCoder *)coder
{
	NSMutableData *elements = [NSMutableData data];
	CGPathApply(_path, (__bridge void *)elements, collectElements);
	[coder encodeObject:elements forKey:@"DarlingElements"];
	[coder encodeDouble:_lineWidth forKey:@"DarlingLineWidth"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self init])) {
		NSData *data = [coder decodeObjectOfClass:[NSData class] forKey:@"DarlingElements"];
		const struct reverseElement *e = [data bytes];
		for (NSUInteger i = 0; i < [data length] / sizeof(*e); i++) {
			switch (e[i].type) {
			case kCGPathElementMoveToPoint: [self moveToPoint:e[i].points[0]]; break;
			case kCGPathElementAddLineToPoint: [self addLineToPoint:e[i].points[0]]; break;
			case kCGPathElementAddQuadCurveToPoint: [self addQuadCurveToPoint:e[i].points[1] controlPoint:e[i].points[0]]; break;
			case kCGPathElementAddCurveToPoint:
				[self addCurveToPoint:e[i].points[2] controlPoint1:e[i].points[0] controlPoint2:e[i].points[1]];
				break;
			case kCGPathElementCloseSubpath: [self closePath]; break;
			}
		}
		_lineWidth = [coder decodeDoubleForKey:@"DarlingLineWidth"];
	}
	return self;
}

- (void)moveToPoint:(CGPoint)point
{
	CGPathMoveToPoint(_path, NULL, point.x, point.y);
}

- (void)addLineToPoint:(CGPoint)point
{
	if (CGPathIsEmpty(_path))
		return;
	CGPathAddLineToPoint(_path, NULL, point.x, point.y);
}

- (void)addCurveToPoint:(CGPoint)end controlPoint1:(CGPoint)c1 controlPoint2:(CGPoint)c2
{
	if (CGPathIsEmpty(_path))
		return;
	CGPathAddCurveToPoint(_path, NULL, c1.x, c1.y, c2.x, c2.y, end.x, end.y);
}

- (void)addQuadCurveToPoint:(CGPoint)end controlPoint:(CGPoint)control
{
	if (CGPathIsEmpty(_path))
		return;
	CGPathAddQuadCurveToPoint(_path, NULL, control.x, control.y, end.x, end.y);
}

/* UIKit's y axis points down, so what it calls clockwise is the direction
 * CoreGraphics calls counterclockwise. */
- (void)addArcWithCenter:(CGPoint)center radius:(CGFloat)radius startAngle:(CGFloat)start
                endAngle:(CGFloat)end clockwise:(BOOL)clockwise
{
	CGPathAddArc(_path, NULL, center.x, center.y, radius, start, end, !clockwise);
}

- (void)closePath
{
	if (!CGPathIsEmpty(_path))
		CGPathCloseSubpath(_path);
}

- (void)removeAllPoints
{
	CGPathRelease(_path);
	_path = CGPathCreateMutable();
}

- (void)appendPath:(UIBezierPath *)other
{
	if (other != nil)
		CGPathAddPath(_path, NULL, other->_path);
}

- (UIBezierPath *)bezierPathByReversingPath
{
	NSMutableData *data = [NSMutableData data];
	CGPathApply(_path, (__bridge void *)data, collectElements);
	const struct reverseElement *e = [data bytes];
	NSInteger count = [data length] / sizeof(*e);
	UIBezierPath *result = [self copy];
	[result removeAllPoints];
	/* Each subpath is walked backwards from its last point. */
	NSInteger first = 0;
	while (first < count) {
		NSInteger last = first + 1;
		while (last < count && e[last].type != kCGPathElementMoveToPoint)
			last++;
		BOOL closed = e[last - 1].type == kCGPathElementCloseSubpath;
		NSInteger end = closed ? last - 1 : last;
		static const int final[] = { 0, 0, 1, 2 };
		if (end > first) {
			[result moveToPoint:e[end - 1].points[final[e[end - 1].type]]];
			for (NSInteger i = end - 1; i > first; i--) {
				CGPoint to = e[i - 1].points[final[e[i - 1].type]];
				if (e[i].type == kCGPathElementAddQuadCurveToPoint)
					[result addQuadCurveToPoint:to controlPoint:e[i].points[0]];
				else if (e[i].type == kCGPathElementAddCurveToPoint)
					[result addCurveToPoint:to controlPoint1:e[i].points[1] controlPoint2:e[i].points[0]];
				else
					[result addLineToPoint:to];
			}
			if (closed)
				[result closePath];
		}
		first = last;
	}
	return result;
}

- (void)applyTransform:(CGAffineTransform)transform
{
	CGMutablePathRef moved = CGPathCreateMutable();
	CGPathAddPath(moved, &transform, _path);
	CGPathRelease(_path);
	_path = moved;
}

- (BOOL)isEmpty { return CGPathIsEmpty(_path); }

- (CGRect)bounds
{
	return CGPathIsEmpty(_path) ? CGRectNull : CGPathGetPathBoundingBox(_path);
}

- (CGPoint)currentPoint
{
	return CGPathIsEmpty(_path) ? CGPointZero : CGPathGetCurrentPoint(_path);
}

- (BOOL)containsPoint:(CGPoint)point
{
	return CGPathContainsPoint(_path, NULL, point, _evenOdd);
}

- (CGFloat)lineWidth { return _lineWidth; }
- (void)setLineWidth:(CGFloat)width { _lineWidth = width; }
- (CGLineCap)lineCapStyle { return _lineCap; }
- (void)setLineCapStyle:(CGLineCap)cap { _lineCap = cap; }
- (CGLineJoin)lineJoinStyle { return _lineJoin; }
- (void)setLineJoinStyle:(CGLineJoin)join { _lineJoin = join; }
- (CGFloat)miterLimit { return _miterLimit; }
- (void)setMiterLimit:(CGFloat)limit { _miterLimit = limit; }
- (CGFloat)flatness { return _flatness; }
- (void)setFlatness:(CGFloat)flatness { _flatness = flatness; }
- (BOOL)usesEvenOddFillRule { return _evenOdd; }
- (void)setUsesEvenOddFillRule:(BOOL)evenOdd { _evenOdd = evenOdd; }

- (void)setLineDash:(const CGFloat *)pattern count:(NSInteger)count phase:(CGFloat)phase
{
	_dashes = pattern != NULL && count > 0 ? [NSData dataWithBytes:pattern length:count * sizeof(CGFloat)] : nil;
	_dashPhase = phase;
}

- (void)getLineDash:(CGFloat *)pattern count:(NSInteger *)count phase:(CGFloat *)phase
{
	if (pattern != NULL)
		[_dashes getBytes:pattern length:[_dashes length]];
	if (count != NULL)
		*count = [_dashes length] / sizeof(CGFloat);
	if (phase != NULL)
		*phase = _dashPhase;
}

/* Runs draw with the context's state saved and the path's parameters set. */
- (void)_drawWith:(CGBlendMode)mode alpha:(CGFloat)alpha block:(void (^)(CGContextRef))draw
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	if (context == NULL)
		return;
	CGContextSaveGState(context);
	CGContextSetBlendMode(context, mode);
	CGContextSetAlpha(context, alpha);
	CGContextBeginPath(context);
	CGContextAddPath(context, _path);
	draw(context);
	CGContextRestoreGState(context);
}

- (void)fillWithBlendMode:(CGBlendMode)mode alpha:(CGFloat)alpha
{
	[self _drawWith:mode alpha:alpha block:^(CGContextRef context) {
		CGContextSetFlatness(context, self->_flatness);
		if (self->_evenOdd)
			CGContextEOFillPath(context);
		else
			CGContextFillPath(context);
	}];
}

- (void)strokeWithBlendMode:(CGBlendMode)mode alpha:(CGFloat)alpha
{
	[self _drawWith:mode alpha:alpha block:^(CGContextRef context) {
		CGContextSetFlatness(context, self->_flatness);
		CGContextSetLineWidth(context, self->_lineWidth);
		CGContextSetLineCap(context, self->_lineCap);
		CGContextSetLineJoin(context, self->_lineJoin);
		CGContextSetMiterLimit(context, self->_miterLimit);
		if (self->_dashes != nil)
			CGContextSetLineDash(context, self->_dashPhase, [self->_dashes bytes], [self->_dashes length] / sizeof(CGFloat));
		CGContextStrokePath(context);
	}];
}

- (void)fill { [self fillWithBlendMode:kCGBlendModeNormal alpha:1]; }
- (void)stroke { [self strokeWithBlendMode:kCGBlendModeNormal alpha:1]; }

- (void)addClip
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	if (context == NULL || CGPathIsEmpty(_path))
		return;
	CGContextBeginPath(context);
	CGContextAddPath(context, _path);
	if (_evenOdd)
		CGContextEOClip(context);
	else
		CGContextClip(context);
}

@end
