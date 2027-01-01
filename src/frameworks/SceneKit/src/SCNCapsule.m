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

#import <SceneKit/SCNCapsule.h>
#import <darling-stub-forwarding.h>
#import <SceneKit/SceneKitTypes.h>
#include <math.h>

@implementation SCNCapsule

@synthesize capRadius = _capRadius;
@synthesize height = _height;

+ (instancetype)capsuleWithCapRadius:(CGFloat)capRadius height:(CGFloat)height
{
    SCNCapsule *capsule = [[[self alloc] init] autorelease];
    capsule.capRadius = capRadius;
    capsule.height = height;
    return capsule;
}

// Centred, its axis along y; height includes the caps. Empty unless 0 < 2 * capRadius <= height.
// https://developer.apple.com/documentation/scenekit/scncapsule
- (BOOL)getBoundingBoxMin:(SCNVector3 *)min max:(SCNVector3 *)max
{
    if (_hasBoundingBoxOverride)
        return [super getBoundingBoxMin:min max:max];
    BOOL found = _capRadius > 0 && _height >= 2 * _capRadius;
    if (min)
        *min = found ? ((SCNVector3){ -_capRadius, -_height / 2, -_capRadius }) : SCNVector3Zero;
    if (max)
        *max = found ? ((SCNVector3){ _capRadius, _height / 2, _capRadius }) : SCNVector3Zero;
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
        *radius = found ? _height / 2 : 0;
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
