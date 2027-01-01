/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <MapKit/MKOverlayPathRenderer.h>
#import <darling-stub-forwarding.h>

@implementation MKOverlayPathRenderer

@synthesize fillColor = _fillColor;
@synthesize strokeColor = _strokeColor;
@synthesize lineWidth = _lineWidth;
@synthesize lineJoin = _lineJoin;
@synthesize lineCap = _lineCap;
@synthesize miterLimit = _miterLimit;
@synthesize lineDashPhase = _lineDashPhase;
@synthesize lineDashPattern = _lineDashPattern;

// First values: Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_geometry.m.
- (instancetype)initWithOverlay:(id<MKOverlay>)overlay
{
    if ((self = [super initWithOverlay:overlay]))
    {
        _lineJoin = kCGLineJoinRound;
        _lineCap = kCGLineCapRound;
    }
    return self;
}

- (void)dealloc
{
    [_fillColor release];
    [_strokeColor release];
    [_lineDashPattern release];
    CGPathRelease(_path);
    [super dealloc];
}

- (CGPathRef)path
{
    if (_path == NULL)
        [self createPath];
    return _path;
}

- (void)setPath:(CGPathRef)path
{
    CGPathRef copy = path != NULL ? CGPathCreateCopy(path) : NULL;
    CGPathRelease(_path);
    _path = copy;
}

- (void)createPath
{
}

- (void)invalidatePath
{
    self.path = NULL;
    [self setNeedsDisplay];
}

// GUESS: a miter limit of 0 leaves that of the context.
- (void)applyStrokePropertiesToContext:(CGContextRef)context atZoomScale:(MKZoomScale)zoomScale
{
    CGContextSetStrokeColorWithColor(context, [self.strokeColor CGColor]);
    CGContextSetLineWidth(context, self.lineWidth / zoomScale);
    CGContextSetLineJoin(context, self.lineJoin);
    CGContextSetLineCap(context, self.lineCap);
    if (self.miterLimit > 0.0)
        CGContextSetMiterLimit(context, self.miterLimit);
    NSArray<NSNumber *> *pattern = self.lineDashPattern;
    if ([pattern count] > 0)
    {
        CGFloat lengths[[pattern count]];
        for (NSUInteger i = 0; i < [pattern count]; i++)
            lengths[i] = [[pattern objectAtIndex:i] doubleValue] / zoomScale;
        CGContextSetLineDash(context, self.lineDashPhase / zoomScale, lengths, [pattern count]);
    }
}

- (void)applyFillPropertiesToContext:(CGContextRef)context atZoomScale:(MKZoomScale)zoomScale
{
    CGContextSetFillColorWithColor(context, [self.fillColor CGColor]);
}

- (void)strokePath:(CGPathRef)path inContext:(CGContextRef)context
{
    CGContextAddPath(context, path);
    CGContextStrokePath(context);
}

// Even-odd, so the inner polygons of a polygon are holes.
- (void)fillPath:(CGPathRef)path inContext:(CGContextRef)context
{
    CGContextAddPath(context, path);
    CGContextEOFillPath(context);
}

- (void)drawMapRect:(MKMapRect)mapRect zoomScale:(MKZoomScale)zoomScale inContext:(CGContextRef)context
{
    CGPathRef path = self.path;
    if (path == NULL)
        return;
    if (self.fillColor != nil)
    {
        [self applyFillPropertiesToContext:context atZoomScale:zoomScale];
        [self fillPath:path inContext:context];
    }
    if (self.strokeColor != nil && self.lineWidth > 0.0)
    {
        [self applyStrokePropertiesToContext:context atZoomScale:zoomScale];
        [self strokePath:path inContext:context];
    }
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
