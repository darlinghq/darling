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

#import <SceneKit/SCNLight.h>
#import <SceneKit/SceneKit.h>
#import <AppKit/NSColor.h>
#import <darling-stub-forwarding.h>

@implementation SCNLight

@synthesize type = _type;
@synthesize name = _name;
@synthesize color = _color;
@synthesize intensity = _intensity;
@synthesize temperature = _temperature;
@synthesize castsShadow = _castsShadow;

- (instancetype)init
{
    if ((self = [super init])) {
        _type = [SCNLightTypeOmni copy];
        _color = [[NSColor colorWithSRGBRed:1 green:1 blue:1 alpha:1] retain];
        _intensity = 1000;
        _temperature = 6500;
    }
    return self;
}

- (void)dealloc
{
    [_type release];
    [_name release];
    [_color release];
    [super dealloc];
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
