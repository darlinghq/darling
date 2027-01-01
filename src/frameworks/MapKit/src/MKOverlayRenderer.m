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

#import <MapKit/MKOverlayRenderer.h>
#import <darling-stub-forwarding.h>

#import "MKOverlayInternal.h"

@implementation MKOverlayRenderer

@synthesize overlay = _overlay;
@synthesize alpha = _alpha;

- (instancetype)initWithOverlay:(id<MKOverlay>)overlay
{
    if ((self = [super init]))
    {
        _overlay = [overlay retain];
        _alpha = 1.0;
    }
    return self;
}

- (void)dealloc
{
    [_overlay release];
    [super dealloc];
}

- (void)setAlpha:(CGFloat)alpha
{
    _alpha = alpha;
    [self setNeedsDisplay];
}

- (CGPoint)pointForMapPoint:(MKMapPoint)mapPoint
{
    MKMapPoint origin = _overlay.boundingMapRect.origin;
    return CGPointMake(mapPoint.x - origin.x, mapPoint.y - origin.y);
}

- (MKMapPoint)mapPointForPoint:(CGPoint)point
{
    MKMapPoint origin = _overlay.boundingMapRect.origin;
    return MKMapPointMake(origin.x + point.x, origin.y + point.y);
}

- (CGRect)rectForMapRect:(MKMapRect)mapRect
{
    CGPoint origin = [self pointForMapPoint:mapRect.origin];
    return CGRectMake(origin.x, origin.y, mapRect.size.width, mapRect.size.height);
}

- (MKMapRect)mapRectForRect:(CGRect)rect
{
    MKMapPoint origin = [self mapPointForPoint:rect.origin];
    return MKMapRectMake(origin.x, origin.y, rect.size.width, rect.size.height);
}

- (BOOL)canDrawMapRect:(MKMapRect)mapRect zoomScale:(MKZoomScale)zoomScale
{
    return YES;
}

- (void)drawMapRect:(MKMapRect)mapRect zoomScale:(MKZoomScale)zoomScale inContext:(CGContextRef)context
{
}

- (void)setNeedsDisplay
{
    [[NSNotificationCenter defaultCenter] postNotificationName:DarlingMKRendererNeedsDisplay object:self];
}

// The map draws all of an overlay again.
- (void)setNeedsDisplayInMapRect:(MKMapRect)mapRect
{
    [self setNeedsDisplay];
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
