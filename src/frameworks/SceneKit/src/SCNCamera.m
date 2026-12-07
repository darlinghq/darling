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

#import <SceneKit/SCNCamera.h>
#import <darling-stub-forwarding.h>

@implementation SCNCamera

@synthesize fieldOfView = _fieldOfView;
@synthesize zNear = _zNear;
@synthesize zFar = _zFar;
@synthesize orthographicScale = _orthographicScale;
@synthesize usesOrthographicProjection = _usesOrthographicProjection;
@synthesize projectionTransform = _projectionTransform;

- (instancetype)init
{
    if ((self = [super init])) {
        _fieldOfView = 60;
        _zNear = 1;
        _zFar = 100;
        _orthographicScale = 1;
        _projectionTransform = (CATransform3D){ .m11 = 1, .m22 = 1, .m33 = 1, .m44 = 1 };
    }
    return self;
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
