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

#import <SceneKit/SCNGeometrySource.h>
#import <darling-stub-forwarding.h>

@implementation SCNGeometrySource

@synthesize data = _data;
@synthesize semantic = _semantic;
@synthesize vectorCount = _vectorCount;
@synthesize floatComponents = _floatComponents;
@synthesize componentsPerVector = _componentsPerVector;
@synthesize bytesPerComponent = _bytesPerComponent;
@synthesize dataOffset = _dataOffset;
@synthesize dataStride = _dataStride;

+ (instancetype)geometrySourceWithData:(NSData *)data
                              semantic:(NSString *)semantic
                           vectorCount:(NSInteger)vectorCount
                       floatComponents:(BOOL)floatComponents
                   componentsPerVector:(NSInteger)componentsPerVector
                     bytesPerComponent:(NSInteger)bytesPerComponent
                            dataOffset:(NSInteger)offset
                            dataStride:(NSInteger)stride
{
    SCNGeometrySource *source = [[[self alloc] init] autorelease];
    source->_data = [data retain];
    source->_semantic = [semantic copy];
    source->_vectorCount = vectorCount;
    source->_floatComponents = floatComponents;
    source->_componentsPerVector = componentsPerVector;
    source->_bytesPerComponent = bytesPerComponent;
    source->_dataOffset = offset;
    source->_dataStride = stride;
    return source;
}

- (void)dealloc
{
    [_data release];
    [_semantic release];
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
