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

#import <MapKit/MKCircle.h>
#import <darling-stub-forwarding.h>

@implementation MKCircle

@synthesize coordinate = _coordinate;
@synthesize radius = _radius;
@synthesize boundingMapRect = _boundingMapRect;

+ (instancetype)circleWithCenterCoordinate:(CLLocationCoordinate2D)coord radius:(CLLocationDistance)radius
{
    MKCircle *circle = [[[self alloc] init] autorelease];
    MKMapPoint center = MKMapPointForCoordinate(coord);
    double points = radius * MKMapPointsPerMeterAtLatitude(coord.latitude);
    circle->_coordinate = coord;
    circle->_radius = radius;
    circle->_boundingMapRect = MKMapRectMake(center.x - points, center.y - points, 2.0 * points, 2.0 * points);
    return circle;
}

// GUESS: macOS 26.7.3 gives a radius that is 0.2 % smaller.
+ (instancetype)circleWithMapRect:(MKMapRect)mapRect
{
    CLLocationCoordinate2D center = MKCoordinateForMapPoint(MKMapPointMake(MKMapRectGetMidX(mapRect), MKMapRectGetMidY(mapRect)));
    double points = fmax(mapRect.size.width, mapRect.size.height) / 2.0;
    return [self circleWithCenterCoordinate:center radius:points * MKMetersPerMapPointAtLatitude(center.latitude)];
}

- (BOOL)intersectsMapRect:(MKMapRect)mapRect
{
    return MKMapRectIntersectsRect(_boundingMapRect, mapRect);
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
