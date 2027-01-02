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

#import <MapKit/MKMapCamera.h>
#import <darling-stub-forwarding.h>

@implementation MKMapCamera

@synthesize centerCoordinate = _centerCoordinate;
@synthesize centerCoordinateDistance = _centerCoordinateDistance;
@synthesize heading = _heading;
@synthesize pitch = _pitch;

+ (BOOL)supportsSecureCoding
{
    return YES;
}

+ (instancetype)camera
{
    return [[[self alloc] init] autorelease];
}

+ (instancetype)cameraLookingAtCenterCoordinate:(CLLocationCoordinate2D)centerCoordinate
                                   fromDistance:(CLLocationDistance)distance
                                          pitch:(CGFloat)pitch
                                        heading:(CLLocationDirection)heading
{
    MKMapCamera *camera = [self camera];
    camera.centerCoordinate = centerCoordinate;
    camera.centerCoordinateDistance = distance;
    camera.pitch = pitch;
    camera.heading = heading;
    return camera;
}

+ (instancetype)cameraLookingAtCenterCoordinate:(CLLocationCoordinate2D)centerCoordinate
                              fromEyeCoordinate:(CLLocationCoordinate2D)eyeCoordinate
                                    eyeAltitude:(CLLocationDistance)eyeAltitude
{
    MKMapPoint eye = MKMapPointForCoordinate(eyeCoordinate), center = MKMapPointForCoordinate(centerCoordinate);
    double east = center.x - eye.x, north = eye.y - center.y;
    double ground = hypot(east, north) * MKMetersPerMapPointAtLatitude((eyeCoordinate.latitude + centerCoordinate.latitude) / 2.0);
    double heading = ground > 0.0 ? atan2(east, north) * 180.0 / M_PI : 0.0;
    return [self cameraLookingAtCenterCoordinate:centerCoordinate
                                    fromDistance:hypot(ground, eyeAltitude)
                                           pitch:ground > 0.0 ? atan2(ground, eyeAltitude) * 180.0 / M_PI : 0.0
                                         heading:heading < 0.0 ? heading + 360.0 : heading];
}

- (CLLocationDistance)altitude
{
    return _centerCoordinateDistance * cos(_pitch * M_PI / 180.0);
}

// GUESS: a camera that looks along the ground keeps its distance.
- (void)setAltitude:(CLLocationDistance)altitude
{
    double part = cos(_pitch * M_PI / 180.0);
    if (fabs(part) > 1e-6)
        self.centerCoordinateDistance = altitude / part;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super init]))
    {
        _centerCoordinate = CLLocationCoordinate2DMake([coder decodeDoubleForKey:@"latitude"], [coder decodeDoubleForKey:@"longitude"]);
        _centerCoordinateDistance = [coder decodeDoubleForKey:@"distance"];
        _pitch = [coder decodeDoubleForKey:@"pitch"];
        _heading = [coder decodeDoubleForKey:@"heading"];
    }
    return self;
}

// GUESS: the keys are our own; archives of macOS are not readable.
- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeDouble:_centerCoordinate.latitude forKey:@"latitude"];
    [coder encodeDouble:_centerCoordinate.longitude forKey:@"longitude"];
    [coder encodeDouble:_centerCoordinateDistance forKey:@"distance"];
    [coder encodeDouble:_pitch forKey:@"pitch"];
    [coder encodeDouble:_heading forKey:@"heading"];
}

- (id)copyWithZone:(NSZone *)zone
{
    MKMapCamera *copy = [[[self class] allocWithZone:zone] init];
    copy->_centerCoordinate = _centerCoordinate;
    copy->_centerCoordinateDistance = _centerCoordinateDistance;
    copy->_pitch = _pitch;
    copy->_heading = _heading;
    return copy;
}

- (BOOL)isEqual:(id)object
{
    if (![object isKindOfClass:[MKMapCamera class]])
        return NO;
    MKMapCamera *other = object;
    return _centerCoordinate.latitude == other->_centerCoordinate.latitude && _centerCoordinate.longitude == other->_centerCoordinate.longitude &&
           _centerCoordinateDistance == other->_centerCoordinateDistance && _pitch == other->_pitch && _heading == other->_heading;
}

- (NSUInteger)hash
{
    return [@(_centerCoordinate.latitude) hash] ^ [@(_centerCoordinateDistance) hash];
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
