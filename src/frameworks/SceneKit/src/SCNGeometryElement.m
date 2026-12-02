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

#import <SceneKit/SCNGeometryElement.h>
#import <darling-stub-forwarding.h>

@implementation SCNGeometryElement

@synthesize data = _data;
@synthesize primitiveType = _primitiveType;
@synthesize primitiveCount = _primitiveCount;
@synthesize bytesPerIndex = _bytesPerIndex;

+ (instancetype)geometryElementWithData:(NSData *)data
                          primitiveType:(SCNGeometryPrimitiveType)primitiveType
                         primitiveCount:(NSInteger)primitiveCount
                          bytesPerIndex:(NSInteger)bytesPerIndex
{
    SCNGeometryElement *element = [[[self alloc] init] autorelease];
    element->_data = [data retain];
    element->_primitiveType = primitiveType;
    element->_primitiveCount = primitiveCount;
    element->_bytesPerIndex = bytesPerIndex;
    return element;
}

- (void)dealloc
{
    [_data release];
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
