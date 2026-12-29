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

#import <MapKit/MKPolylineRenderer.h>
#import <darling-stub-forwarding.h>

#import "MKOverlayInternal.h"

@implementation MKPolylineRenderer

- (instancetype)initWithPolyline:(MKPolyline *)polyline
{
    return [self initWithOverlay:polyline];
}

- (MKPolyline *)polyline
{
    return (MKPolyline *)self.overlay;
}

- (void)createPath
{
    MKPolyline *polyline = self.polyline;
    CGMutablePathRef path = CGPathCreateMutable();
    DarlingMKAddPoints(path, self, polyline);
    self.path = path;
    CGPathRelease(path);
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
