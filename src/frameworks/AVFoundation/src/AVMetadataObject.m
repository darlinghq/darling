/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import <AVFoundation/AVMetadataObject.h>
#import <darling-stub-forwarding.h>

@implementation AVMetadataObject

@synthesize time = _time;
@synthesize duration = _duration;
@synthesize bounds = _bounds;
@synthesize type = _type;

- (void)dealloc {
    [_type release];
    [super dealloc];
}

// The objects are immutable.
- (id)copyWithZone:(NSZone *)zone {
    return [self retain];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

@implementation AVMetadataBodyObject
@synthesize bodyID = _bodyID;
@end

@implementation AVMetadataHumanBodyObject
@end

@implementation AVMetadataHumanFullBodyObject
@end

@implementation AVMetadataCatBodyObject
@end

@implementation AVMetadataDogBodyObject
@end

@implementation AVMetadataSalientObject
@synthesize objectID = _objectID;
@end
