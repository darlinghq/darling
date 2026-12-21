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

// Private declarations shared by the ModelIO implementation files.

#ifndef _MDL_INTERNAL_H_
#define _MDL_INTERNAL_H_

#import <Foundation/Foundation.h>
#import <ModelIO/MDLMeshBufferData.h>
#import <ModelIO/MDLMeshBufferZoneDefault.h>
#import <ModelIO/MDLVertexAttribute.h>
#import <darling-stub-forwarding.h>

// Classes in this framework that are only partly implemented keep forwarding the rest of their selectors
// to the stub machinery, as the fully stubbed classes do.
#define MDL_STUB_FORWARDING \
- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
{ \
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector); \
} \
- (void)forwardInvocation:(NSInvocation *)anInvocation \
{ \
    DarlingStubForwardInvocation(self, anInvocation); \
} \
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
{ \
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector); \
} \
+ (void)forwardInvocation:(NSInvocation *)anInvocation \
{ \
    DarlingStubForwardInvocation(self, anInvocation); \
}

@interface MDLMeshBufferZoneDefault ()
- (instancetype)initWithCapacity:(NSUInteger)capacity allocator:(id)allocator;
@end

@interface MDLMeshBufferData ()
// A buffer made by an allocator, from one of its zones if it has any, and reporting them.
- (instancetype)initWithType:(MDLMeshBufferType)type
                        data:(NSData *)data
                   allocator:(id<MDLMeshBufferAllocator>)allocator
                        zone:(id<MDLMeshBufferZone>)zone;
@end

// The number of components of a vertex format (0 for MDLVertexFormatInvalid).
NSUInteger MDLVertexFormatComponentCount(MDLVertexFormat format);
// The size in bytes of one vertex of this format.
NSUInteger MDLVertexFormatByteSize(MDLVertexFormat format);
// Reads the components of one vertex in the given format as floats, normalized formats mapped to 0..1 or -1..1.
// Components the format lacks are set to 0, except w, which is set to 1. Returns NO for a format that cannot be read.
BOOL MDLVertexFormatReadFloats(MDLVertexFormat format, const void *src, float out[4]);
// Writes the components of float4 into one vertex of the given format. Returns NO for a format that cannot be written.
BOOL MDLVertexFormatWriteFloats(MDLVertexFormat format, void *dst, const float in[4]);

#include "MDLUSDReader.h"

#endif
