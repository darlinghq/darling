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
#import <SceneKit/SceneKit.h>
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

// The factories convert each CGFloat component to a tightly packed 32-bit float (probe X98).
static SCNGeometrySource *sourceFromBuffer(Class cls, const CGFloat *buffer, NSInteger count, NSString *semantic,
                                           NSInteger comps)
{
    NSInteger stride = comps * (NSInteger)sizeof(float);
    NSInteger bytes = 0;
    NSData *data = nil;
    // GUESS: a NULL buffer with count > 0 gives an empty source; the real behaviour is unknown.
    if (count > 0 && buffer != NULL && !__builtin_mul_overflow(count, stride, &bytes)) {
        float *out = malloc((size_t)bytes);
        if (out) {
            for (NSInteger i = 0; i < count * comps; i++)
                out[i] = (float)buffer[i];
            data = [NSData dataWithBytesNoCopy:out length:(NSUInteger)bytes freeWhenDone:YES];
        }
    }
    if (!data) {
        count = 0;
        data = [NSData data];
    }
    return [cls geometrySourceWithData:data
                              semantic:semantic
                           vectorCount:count
                       floatComponents:YES
                   componentsPerVector:comps
                     bytesPerComponent:sizeof(float)
                            dataOffset:0
                            dataStride:stride];
}

+ (instancetype)geometrySourceWithVertices:(const SCNVector3 *)vertices count:(NSInteger)count
{
    return sourceFromBuffer(self, (const CGFloat *)vertices, count, SCNGeometrySourceSemanticVertex, 3);
}

+ (instancetype)geometrySourceWithNormals:(const SCNVector3 *)normals count:(NSInteger)count
{
    return sourceFromBuffer(self, (const CGFloat *)normals, count, SCNGeometrySourceSemanticNormal, 3);
}

+ (instancetype)geometrySourceWithTextureCoordinates:(const CGPoint *)texcoord count:(NSInteger)count
{
    return sourceFromBuffer(self, (const CGFloat *)texcoord, count, SCNGeometrySourceSemanticTexcoord, 2);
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
