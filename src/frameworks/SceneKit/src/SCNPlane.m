/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

#import <SceneKit/SCNPlane.h>
#import <darling-stub-forwarding.h>
#import <SceneKit/SceneKitTypes.h>
#include <math.h>

@implementation SCNPlane

@synthesize width = _width;
@synthesize height = _height;

+ (instancetype)planeWithWidth:(double)width height:(double)height
{
    SCNPlane *plane = [[[self alloc] init] autorelease];
    plane.width = width;
    plane.height = height;
    return plane;
}

// Centred, in the x and y axes; a width or height of zero or less is an empty geometry.
// https://developer.apple.com/documentation/scenekit/scnplane
- (BOOL)getBoundingBoxMin:(SCNVector3 *)min max:(SCNVector3 *)max
{
    if (_hasBoundingBoxOverride)
        return [super getBoundingBoxMin:min max:max];
    BOOL found = _width > 0 && _height > 0;
    if (min)
        *min = found ? ((SCNVector3){ -_width / 2, -_height / 2, 0 }) : SCNVector3Zero;
    if (max)
        *max = found ? ((SCNVector3){ _width / 2, _height / 2, 0 }) : SCNVector3Zero;
    return found;
}

- (BOOL)getBoundingSphereCenter:(SCNVector3 *)center radius:(CGFloat *)radius
{
    if (_hasBoundingBoxOverride)
        return [super getBoundingSphereCenter:center radius:radius];
    BOOL found = [self getBoundingBoxMin:NULL max:NULL];
    if (center)
        *center = SCNVector3Zero;
    if (radius)
        *radius = found ? sqrt(_width * _width + _height * _height) / 2 : 0;
    return found;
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
